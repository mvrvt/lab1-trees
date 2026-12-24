// ========== Замеры скорости дерева ==========
// Собирать ТОЛЬКО в Release без санитайзеров, иначе цифры бессмысленны:
//   cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DENABLE_SANITIZERS=OFF
//   cmake --build build-release --target benchmarks
//   ./build-release/benchmarks            -> benchmarks.csv, memory.csv, search_comparisons.csv
//   ./build-release/benchmarks --huge     -> results/huge.csv (10^8 элементов, нужно ~6 ГБ памяти)
//   ./build-release/benchmarks --max 100000   (быстрый прогон до 10^5)
//   ./build-release/benchmarks --comparisons --max 1000000 -> results/search_comparisons.csv
// Графики по CSV рисует bench/plot.py (matplotlib).
//
// Как меряем:
// * часы std::chrono::steady_clock - монотонные, их не сдвигает синхронизация времени;
// * в CSV сохраняются медиана, минимум, максимум и число повторов;
// * в замер входит только сама операция: подготовка данных и удаление дерева - вне замера;
// * результаты обходов и поиска складываются в volatile-переменную, чтобы компилятор
//   не выкинул "бесполезный" цикл;
// * входные данные - числа 0..n-1, перемешанные генератором с фиксированным seed:
//   все запуски получают одни и те же данные.

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#if defined(__APPLE__)
#include <malloc/malloc.h> // malloc_zone_statistics
#elif defined(__GLIBC__)
#include <malloc.h> // mallinfo2
#endif

#include "lab2_files/DynamicArray.hpp"
#include "tree/BinarySearchTree.hpp"

namespace {

using Tree = BinarySearchTree<int>;
using Clock = std::chrono::steady_clock;

volatile long long g_sink = 0; // сюда складываем результаты, чтобы цикл не выкинули

class Stopwatch {
public:
    Stopwatch() : start_(Clock::now()) {}
    double Seconds() const { return std::chrono::duration<double>(Clock::now() - start_).count(); }

private:
    Clock::time_point start_;
};

struct Timing {
    double median;
    double minimum;
    double maximum;
    unsigned long repeats;
};

// Сортировка вставками: повторов всего 1..7.
Timing Summarize(DynamicArray<double> values) {
    for (std::size_t i = 1; i < values.GetSize(); ++i) {
        for (std::size_t j = i; j > 0 && values[j] < values[j - 1]; --j)
            std::swap(values[j], values[j - 1]);
    }
    const unsigned long count = values.GetCount();
    const auto middle = count / 2;
    const double median = count % 2 == 0 ? (values[middle - 1] + values[middle]) / 2 : values[middle];
    return {median, values.GetFirst(), values.GetLast(), count};
}

// Больше повторов там, где один замер быстрый и шумный
int RepeatsFor(unsigned long n) {
    if (n <= 100'000)
        return 7;
    if (n <= 1'000'000)
        return 5;
    return 3;
}

// Повторить measure() repeats раз и свести результаты.
// Долгие замеры (обычное дерево на отсортированных данных - секунды на один прогон)
// останавливаем после трёх повторов, если уже потрачено больше kTimeBudget.
constexpr double kTimeBudget = 3.0;

template <typename Measure>
Timing MeasureRepeated(int repeats, Measure measure) {
    DynamicArray<double> times;
    double total = 0;
    for (int i = 0; i < repeats; ++i) {
        times.Append(measure());
        total += times.GetLast();
        if (times.GetSize() >= 3 && total > kTimeBudget)
            break;
    }
    return Summarize(std::move(times));
}

// ---------- Входные данные ----------
DynamicArray<int> Sorted(unsigned long n) {
    DynamicArray<int> values(n);
    for (std::size_t i = 0; i < n; ++i)
        values[i] = static_cast<int>(i);
    return values;
}

DynamicArray<int> Reversed(unsigned long n) {
    DynamicArray<int> values(n);
    for (std::size_t i = 0; i < n; ++i)
        values[i] = static_cast<int>(n - 1 - i);
    return values;
}

// Перемешивание Фишера-Йетса: каждая перестановка равновероятна
DynamicArray<int> Shuffled(unsigned long n, unsigned seed) {
    DynamicArray<int> values = Sorted(n);
    std::mt19937_64 rng(seed);
    for (std::size_t i = n; i > 1; --i) {
        std::uniform_int_distribution<std::size_t> pick(0, i - 1);
        std::swap(values[i - 1], values[pick(rng)]);
    }
    return values;
}

Tree Build(const DynamicArray<int>& input, Balancing balancing) {
    Tree tree(balancing);
    for (std::size_t i = 0; i < input.GetSize(); ++i)
        tree.Insert(input[i]);
    return tree;
}

// Размеры по декадам. Для квадратичной цепочки BST используем редкую сетку.
DynamicArray<unsigned long> Sizes(unsigned long max_n, bool dense) {
    DynamicArray<unsigned long> sizes;
    const unsigned long standard[] = {10, 20, 50};
    const unsigned long extra[] = {10, 15, 20, 30, 50, 70};
    const unsigned long* factors = dense ? extra : standard;
    const int count = dense ? 6 : 3;
    for (unsigned long scale = 100; scale <= max_n / 10; scale *= 10) {
        for (int i = 0; i < count; ++i) {
            if (factors[i] > max_n / scale)
                break;
            sizes.Append(scale * factors[i]);
        }
    }
    return sizes;
}

// ---------- Вывод ----------

std::ofstream OpenCsv(const std::string& path) {
    std::ofstream out(path);
    if (!out)
        throw std::runtime_error("cannot open " + path);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    return out;
}

class Results {
public:
    explicit Results(const std::string& path) : out_(OpenCsv(path)) {
        out_ << "test,variant,n,seconds,height,min_seconds,max_seconds,repeats\n";
    }

    void Add(const char* test, const std::string& variant, unsigned long n, double seconds, unsigned long height = 0) {
        Add(test, variant, n, Timing{seconds, seconds, seconds, 1}, height);
    }

    void Add(const char* test, const std::string& variant, unsigned long n, Timing timing, unsigned long height = 0) {
        const double seconds = timing.median;
        out_ << test << ',' << variant << ',' << n << ',' << seconds << ',' << height
             << ',' << timing.minimum << ',' << timing.maximum << ',' << timing.repeats << '\n';
        out_.flush(); // если прогон прервут, уже снятые точки останутся в файле
        std::printf("  %-10s %-16s n = %10lu  %10.4f с  (%7.1f нс на элемент)", test, variant.c_str(), n, seconds,
                    seconds * 1e9 / static_cast<double>(n));
        if (height > 0)
            std::printf("  высота %lu", height);
        std::printf("\n");
        std::fflush(stdout);
    }

private:
    std::ofstream out_;
};

// ---------- Замеры ----------

// Построение дерева вставками по одной. Высота - у построенного дерева.
void BenchBuild(Results& results, const char* variant, const DynamicArray<int>& input, Balancing balancing) {
    unsigned long height = 0;
    const Timing timing = MeasureRepeated(RepeatsFor(input.GetSize()), [&] {
        Tree tree(balancing);
        Stopwatch watch;
        for (std::size_t i = 0; i < input.GetSize(); ++i)
            tree.Insert(input[i]);
        double elapsed = watch.Seconds();
        height = tree.GetHeight();
        return elapsed; // дерево удаляется здесь, вне замера
    });
    results.Add("build", variant, input.GetSize(), timing, height);
}

// Поиск каждого из n элементов в случайном порядке
void BenchSearch(Results& results, const char* variant, const Tree& tree, const DynamicArray<int>& queries) {
    const Timing timing = MeasureRepeated(RepeatsFor(queries.GetSize()), [&] {
        long long found = 0;
        Stopwatch watch;
        for (std::size_t i = 0; i < queries.GetSize(); ++i)
            found += tree.Contains(queries[i]) ? 1 : 0;
        double elapsed = watch.Seconds();
        g_sink = g_sink + found;
        return elapsed;
    });
    results.Add("search", variant, queries.GetSize(), timing, tree.GetHeight());
}

// Удаление всех n элементов в случайном порядке (дерево строится заново вне замера)
void BenchRemove(Results& results, const char* variant, const DynamicArray<int>& input,
                 const DynamicArray<int>& order, Balancing balancing) {
    const Timing timing = MeasureRepeated(RepeatsFor(input.GetSize()), [&] {
        Tree tree = Build(input, balancing);
        Stopwatch watch;
        for (std::size_t i = 0; i < order.GetSize(); ++i)
            tree.Remove(order[i]);
        return watch.Seconds();
    });
    results.Add("remove", variant, input.GetSize(), timing);
}

// Get(i) для всех i: каждый вызов - спуск от корня по размерам поддеревьев, O(log n)
void BenchGet(Results& results, const Tree& tree) {
    const Timing timing = MeasureRepeated(RepeatsFor(tree.GetCount()), [&] {
        long long sum = 0;
        Stopwatch watch;
        for (std::size_t i = 0; i < tree.GetCount(); ++i)
            sum += tree.Get(i);
        double elapsed = watch.Seconds();
        g_sink = g_sink + sum;
        return elapsed;
    });
    results.Add("ops", "get_index", tree.GetCount(), timing);
}

// Три способа обойти все n элементов + сама прошивка.
// Суффикс "_ordered" означает вставку по возрастанию. Порядок вставки может
// влиять на локальность памяти, точное расположение узлов задаёт аллокатор.
void BenchTraverse(Results& results, Tree& tree, const DynamicArray<int>& input, const std::string& suffix) {
    const unsigned long n = tree.GetCount();
    const int repeats = RepeatsFor(n);

    const Timing iterator = MeasureRepeated(repeats, [&] {
        long long sum = 0;
        Stopwatch watch;
        for (const int& value : tree) // IEnumerator: стек в куче, виртуальные вызовы
            sum += value;
        double elapsed = watch.Seconds();
        g_sink = g_sink + sum;
        return elapsed;
    });
    results.Add("traverse", "iterator" + suffix, n, iterator);

    const Timing traverse = MeasureRepeated(repeats, [&] {
        long long sum = 0;
        Stopwatch watch;
        tree.Traverse(TraversalOrder::kLNR, [&sum](const int& value) { sum += value; });
        double elapsed = watch.Seconds();
        g_sink = g_sink + sum;
        return elapsed;
    });
    results.Add("traverse", "traverse" + suffix, n, traverse);

    const Timing thread = MeasureRepeated(repeats, [&] {
        Tree unthreaded = Build(input, tree.GetBalancing());
        Stopwatch watch;
        unthreaded.Thread(TraversalOrder::kLNR);
        return watch.Seconds();
    });
    results.Add("traverse", "thread_build" + suffix, n, thread);

    tree.Thread(TraversalOrder::kLNR);

    const Timing threaded = MeasureRepeated(repeats, [&] {
        long long sum = 0;
        Stopwatch watch;
        tree.TraverseThreaded([&sum](const int& value) { sum += value; });
        double elapsed = watch.Seconds();
        g_sink = g_sink + sum;
        return elapsed;
    });
    results.Add("traverse", "threaded" + suffix, n, threaded);
}

// ---------- Память ----------

// Сколько байт сейчас занято в куче (0, если на этой системе узнать нельзя)
std::size_t HeapInUse() {
#if defined(__APPLE__)
    malloc_statistics_t stats{};
    malloc_zone_statistics(nullptr, &stats); // nullptr - сумма по всем зонам
    return stats.size_in_use;
#elif defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 33))
    return mallinfo2().uordblks;
#else
    return 0;
#endif
}

// Реальный расход памяти на узел: занятая куча до и после построения AVL из n элементов.
// Больше sizeof(узла), потому что malloc округляет размер блока вверх.
void BenchMemory(const std::string& path, unsigned long max_n) {
    auto out = OpenCsv(path);
    out << "n,heap_bytes,bytes_per_node,sizeof_node\n";
    const std::size_t node_size = sizeof(Tree::BSTNode);
    std::printf("\nПамять: sizeof(BinarySearchTree<int>::BSTNode) = %zu байт\n", node_size);
    double last_per_node = -1.0;
    for (unsigned long n = 1000; n != 0 && n <= max_n; n = n <= max_n / 10 ? n * 10 : 0) {
        DynamicArray<int> input = Shuffled(n, 7);
        const std::size_t before = HeapInUse();
        Tree tree = Build(input, Balancing::kAvl);
        const std::size_t after = HeapInUse();
        if (before == 0 && after == 0) {
            out.close();
            std::printf("  на этой системе занятую кучу узнать нельзя - замер памяти пропущен\n");
            return;
        }
        if (after < before) {
            std::printf("  n = %10lu  занятая куча уменьшилась, замер пропущен\n", n);
            continue;
        }
        const std::size_t used = after - before;
        last_per_node = static_cast<double>(used) / static_cast<double>(n);
        out << n << ',' << used << ',' << last_per_node << ',' << node_size << '\n';
        std::printf("  n = %10lu  куча +%12zu байт  = %.1f байт на узел\n", n, used, last_per_node);
    }
    out.close();
    if (last_per_node >= 0)
        std::printf("  => 10^8 узлов займут около %.1f ГБ\n", last_per_node * 1e8 / 1e9);
}

// ---------- Режимы ----------

void RunAll(const std::string& dir, unsigned long max_n, bool dense) {
    const auto sizes = Sizes(max_n, dense);
    const auto chain_sizes = Sizes(max_n, false);
    const auto measure_chain = [&chain_sizes](unsigned long n) {
        return n <= 50'000 && std::find(chain_sizes.begin(), chain_sizes.end(), n) != chain_sizes.end();
    };
    Results results(dir + "/benchmarks.csv");

    // Обычное BST на монотонном входе строится за O(n^2).
    // Сохраняем прежние пределы замеров для сравнимости с сохранёнными графиками.
    const unsigned long reversed_max = 20'000;

    // Прогрев: первый замер в процессе всегда медленнее (malloc ещё не набрал памяти
    // у системы, процессор не поднял частоту). Делаем холостую работу и выкидываем её.
    {
        Tree warmup = Build(Shuffled(1'000'000, 3), Balancing::kAvl);
        g_sink = g_sink + static_cast<long long>(warmup.GetHeight());
    }

    std::printf("Построение дерева (вставка n элементов)\n");
    for (unsigned long n : sizes) {
        DynamicArray<int> random = Shuffled(n, 1);
        BenchBuild(results, "avl_random", random, Balancing::kAvl);
        BenchBuild(results, "avl_sorted", Sorted(n), Balancing::kAvl);
        BenchBuild(results, "avl_reversed", Reversed(n), Balancing::kAvl);
        BenchBuild(results, "plain_random", random, Balancing::kNone);
        if (measure_chain(n))
            BenchBuild(results, "plain_sorted", Sorted(n), Balancing::kNone);
        if (measure_chain(n) && n <= reversed_max)
            BenchBuild(results, "plain_reversed", Reversed(n), Balancing::kNone);
    }

    std::printf("\nПоиск, удаление, Get(i), обходы\n");
    for (unsigned long n : sizes) {
        DynamicArray<int> input = Shuffled(n, 1);
        DynamicArray<int> queries = Shuffled(n, 2); // другой порядок, чем при вставке

        Tree avl = Build(input, Balancing::kAvl);
        Tree plain = Build(input, Balancing::kNone);
        BenchSearch(results, "avl", avl, queries);
        BenchSearch(results, "plain", plain, queries);
        if (measure_chain(n)) {
            Tree degenerate = Build(Sorted(n), Balancing::kNone);
            BenchSearch(results, "plain_sorted", degenerate, queries);
        }
        BenchRemove(results, "avl", input, queries, Balancing::kAvl);
        BenchRemove(results, "plain", input, queries, Balancing::kNone);
        if (n <= 1'000'000)
            BenchGet(results, avl); // n log n с большой константой - 10^7 не добавляет смысла
        BenchTraverse(results, avl, input, "");
        const auto sorted = Sorted(n);
        Tree ordered = Build(sorted, Balancing::kAvl);
        BenchTraverse(results, ordered, sorted, "_ordered");
    }

    BenchMemory(dir + "/memory.csv", max_n);
}

// Считаем вызовы operator< в настоящем Contains(). Время этого режима не измеряем.
struct CountedKey {
    int value;
    inline static unsigned long comparisons = 0;

    bool operator<(const CountedKey& other) const {
        ++comparisons;
        return value < other.value;
    }
};

void BenchSearchComparisons(std::ofstream& out, const char* variant,
                            const DynamicArray<int>& input, const DynamicArray<int>& queries,
                            Balancing balancing) {
    BinarySearchTree<CountedKey> tree(balancing);
    for (int value : input)
        tree.Insert(CountedKey{value});

    std::uint64_t total = 0;
    unsigned long maximum = 0;
    for (int query : queries) {
        CountedKey::comparisons = 0;
        if (!tree.Contains(CountedKey{query}))
            throw std::logic_error("expected to find a benchmark key");
        const unsigned long count = CountedKey::comparisons;
        total += count;
        if (count > maximum)
            maximum = count;
    }
    out << variant << ',' << tree.GetCount() << ',' << queries.GetSize()
        << ',' << total << ',' << maximum << ',' << tree.GetHeight() << '\n';
}

void RunSearchComparisons(const std::string& dir, unsigned long max_n, bool dense) {
    std::printf("\nЧисло сравнений в Contains()\n");
    auto out = OpenCsv(dir + "/search_comparisons.csv");
    out << "variant,n,queries,total_comparisons,max_comparisons,height\n";
    for (unsigned long n : Sizes(max_n, dense)) {
        const auto queries = Shuffled(n, 2);
        BenchSearchComparisons(out, "avl", Shuffled(n, 1), queries, Balancing::kAvl);
        if (n <= 10'000)
            BenchSearchComparisons(out, "plain_sorted", Sorted(n), queries, Balancing::kNone);
    }
}

// 10^8 элементов: по одному повтору, только AVL (обычное дерево на случайных
// данных ведёт себя так же, а на отсортированных до 10^8 не дойти - n^2).
void RunHuge(const std::string& dir) {
    const unsigned long n = 100'000'000;
    Results results(dir + "/huge.csv");
    std::printf("10^8 элементов (по одному повтору, займёт несколько минут)\n");

    DynamicArray<int> sorted = Sorted(n);
    {
        Stopwatch watch;
        Tree tree = Build(sorted, Balancing::kAvl);
        results.Add("build", "avl_sorted", n, watch.Seconds(), tree.GetHeight());
    }

    DynamicArray<int> random = Shuffled(n, 1);
    Stopwatch watch;
    Tree tree = Build(random, Balancing::kAvl);
    results.Add("build", "avl_random", n, watch.Seconds(), tree.GetHeight());

    DynamicArray<int> queries = Shuffled(n, 2);
    long long found = 0;
    Stopwatch search;
    for (std::size_t i = 0; i < n; ++i)
        found += tree.Contains(queries[i]) ? 1 : 0;
    results.Add("search", "avl", n, search.Seconds(), tree.GetHeight());
    g_sink = g_sink + found;

    long long sum = 0;
    Stopwatch traverse;
    tree.Traverse(TraversalOrder::kLNR, [&sum](const int& value) { sum += value; });
    results.Add("traverse", "traverse", n, traverse.Seconds());
    g_sink = g_sink + sum;
}

} // namespace

int main(int argc, char** argv) {
    std::string dir = "results";
    unsigned long max_n = 10'000'000;
    bool huge = false;
    bool comparisons = false;
    bool dense = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--huge") == 0) {
            huge = true;
        } else if (std::strcmp(argv[i], "--comparisons") == 0) {
            comparisons = true;
        } else if (std::strcmp(argv[i], "--dense") == 0) {
            dense = true;
        } else if (std::strcmp(argv[i], "--max") == 0 && i + 1 < argc) {
            const char* first = argv[++i];
            const char* last = first + std::strlen(first);
            const auto parsed = std::from_chars(first, last, max_n);
            if (parsed.ec != std::errc{} || parsed.ptr != last) {
                std::fprintf(stderr, "--max must be a positive integer\n");
                return 2;
            }
        } else if (std::strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            dir = argv[++i];
        } else {
            std::fprintf(stderr, "usage: %s [--max N] [--out DIR] [--dense] [--huge | --comparisons]\n", argv[0]);
            return 2;
        }
    }
    if (huge && (comparisons || dense)) {
        std::fprintf(stderr, "--huge cannot be combined with --comparisons or --dense\n");
        return 2;
    }
    if (max_n < 1000 || max_n > static_cast<unsigned long>(std::numeric_limits<int>::max())) {
        std::fprintf(stderr, "--max must be between 1000 and %d\n", std::numeric_limits<int>::max());
        return 2;
    }

#ifndef NDEBUG
    std::printf("ВНИМАНИЕ: сборка без оптимизаций (Debug) - цифры будут завышены.\n"
                "Нужно: cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DENABLE_SANITIZERS=OFF\n\n");
#endif

    try {
        std::filesystem::create_directories(dir);
        if (huge) {
            RunHuge(dir);
        } else if (comparisons) {
            RunSearchComparisons(dir, max_n, dense);
        } else {
            RunAll(dir, max_n, dense);
            RunSearchComparisons(dir, std::min(max_n, 1'000'000UL), dense);
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "error: %s\n", error.what());
        return 1;
    }
    std::printf("\nГотово, CSV в папке %s/\n", dir.c_str());
    return 0;
}
