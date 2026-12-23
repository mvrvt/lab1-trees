"""Графики по результатам замеров (bench/benchmarks.cpp).

Запуск из корня лабы:
    .venv/bin/python bench/plot.py   # читает results/*.csv, пишет results/benchmark_results/*.png

matplotlib стоит в виртуальном окружении .venv внутри папки лабы:
    python3 -m venv .venv && .venv/bin/pip install matplotlib

Графики:
    build.png     - время построения дерева от n (обе оси логарифмические) + n log n и n^2
    height.png    - высота дерева от n и теоретические границы AVL
    search.png    - время одного поиска: AVL, обычное дерево, "палка"
    search_comparisons.png - число сравнений в Contains(), если есть search_comparisons.csv
    ops.png       - среднее время по серии вставок, поисков, удалений и Get(i)
    traverse.png  - время на элемент при разных порядках вставки
"""

import csv
import math
import sys
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")  # без окна: только файлы
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.ticker import FuncFormatter  # noqa: E402

RESULTS = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("results")
PLOTS = RESULTS / "benchmark_results"  # сюда кладём графики (CSV остаются в results/)

# Цвета: фиксированный порядок категориальной палитры (проверена на различимость
# при дальтонизме), текст и сетка - нейтральные серые.
SURFACE = "#fcfcfb"
TEXT = "#0b0b0b"
TEXT_SECONDARY = "#52514e"
GRID = "#e4e3df"
REFERENCE = "#8a8984"
SERIES = ["#2a78d6", "#eb6834", "#1baf7a", "#eda100"]

plt.rcParams.update({
    "figure.facecolor": SURFACE,
    "axes.facecolor": SURFACE,
    "savefig.facecolor": SURFACE,
    "axes.edgecolor": GRID,
    "axes.labelcolor": TEXT_SECONDARY,
    "axes.titlecolor": TEXT,
    "axes.titlesize": 13,
    "axes.titleweight": "bold",
    "axes.titlelocation": "left",
    "axes.titlepad": 26,
    "axes.labelsize": 10.5,
    "axes.grid": True,
    "axes.spines.top": False,
    "axes.spines.right": False,
    "grid.color": GRID,
    "grid.linewidth": 0.8,
    "xtick.color": TEXT_SECONDARY,
    "ytick.color": TEXT_SECONDARY,
    "xtick.labelsize": 9.5,
    "ytick.labelsize": 9.5,
    "legend.frameon": False,
    "legend.fontsize": 9.5,
    "legend.labelcolor": TEXT,
    "lines.linewidth": 1.8,
    "lines.markersize": 5,
    "font.size": 10,
})


def load(path):
    """{(test, variant): [(n, seconds, height), ...]} отсортировано по n."""
    data = defaultdict(list)
    if not path.exists():
        return data
    with path.open(newline="") as file:
        for row in csv.DictReader(file):
            key = (row["test"], row["variant"])
            data[key].append((int(row["n"]), float(row["seconds"]), int(row["height"])))
    for points in data.values():
        points.sort()
    return data


def check_timing_data(data):
    sizes = {n for n, _, _ in data[("build", "avl_random")]}
    required = [
        ("build", "avl_sorted"), ("build", "plain_random"),
        ("search", "avl"), ("search", "plain"), ("remove", "avl"),
        ("traverse", "iterator"), ("traverse", "traverse"),
        ("traverse", "iterator_ordered"), ("traverse", "traverse_ordered"),
    ]
    threading = [
        ("traverse", "thread_build"), ("traverse", "threaded"),
        ("traverse", "thread_build_ordered"), ("traverse", "threaded_ordered"),
    ]
    if any(data[key] for key in threading):
        required.extend(threading)
    for key in required:
        missing = sizes - {n for n, _, _ in data[key]}
        if missing:
            sys.exit(f"{RESULTS / 'benchmarks.csv'}: неполный замер {key[0]}/{key[1]}, n={min(missing)}. "
                     "Графики оставлены без изменений.")
    if not sizes:
        sys.exit(f"{RESULTS / 'benchmarks.csv'}: нет замеров построения AVL.")


def power_of_ten(value, _position=None):
    """Подписи оси n: 10³, 10⁴, ... (а не 1000, 10000)."""
    if value <= 0:
        return ""
    exponent = math.log10(value)
    if abs(exponent - round(exponent)) > 1e-9:
        return ""
    digits = str(round(exponent)).translate(str.maketrans("0123456789-", "⁰¹²³⁴⁵⁶⁷⁸⁹⁻"))
    return f"10{digits}"


def setup_n_axis(ax):
    ax.set_xscale("log")
    ax.xaxis.set_major_formatter(FuncFormatter(power_of_ten))
    ax.xaxis.set_minor_formatter(FuncFormatter(lambda *_: ""))
    ax.set_xlabel("число элементов n")


def subtitle(ax, text):
    ax.text(0, 1.02, text, transform=ax.transAxes, color=TEXT_SECONDARY, fontsize=9.5, va="bottom")


def line(ax, points, slot, label, per_element=False, scale=1.0):
    """Линия серии + подпись у последней точки (цвет серии - только у линии, текст серый)."""
    xs = [n for n, _, _ in points]
    ys = [(s / n if per_element else s) * scale for n, s, _ in points]
    color = SERIES[slot]
    ax.plot(xs, ys, color=color, marker="o", label=label,
            markeredgecolor=SURFACE, markeredgewidth=1.2, zorder=3)
    return xs, ys


def end_label(ax, x, y, text, dy=0):
    ax.annotate(text, (x, y), xytext=(8, dy), textcoords="offset points",
                color=TEXT, fontsize=9, va="center")


def reference(ax, xs, ys, text, dy=0):
    # поверх линий данных: на графике высоты AVL из отсортированных данных
    # совпадает с нижней границей точно, и пунктир иначе не виден
    ax.plot(xs, ys, color=REFERENCE, linestyle=(0, (4, 3)), linewidth=1.2, zorder=4)
    end_label(ax, xs[-1], ys[-1], text, dy)


def save(fig, name):
    fig.tight_layout()
    path = PLOTS / name
    fig.savefig(path, dpi=150)
    plt.close(fig)
    print(f"  {path}")


def scaled_reference(points, func):
    """Теоретическая кривая func(n), подогнанная к средней точке серии
    (крайние точки шумнее: на малых n время - микросекунды)."""
    n0, s0, _ = points[len(points) // 2]
    factor = s0 / func(n0)
    xs = [n for n, _, _ in points]
    return xs, [func(n) * factor for n in xs]


# ---------- графики ----------

def plot_build(data):
    fig, ax = plt.subplots(figsize=(8.6, 5.4))
    series = [
        (("build", "avl_random"), 0, "AVL, случайные"),
        (("build", "avl_sorted"), 1, "AVL, отсортированные"),
        (("build", "plain_random"), 2, "обычное, случайные"),
        (("build", "plain_sorted"), 3, "обычное, отсортированные"),
    ]
    for key, slot, label in series:
        if data[key]:
            line(ax, data[key], slot, label)

    if data[("build", "avl_random")]:
        xs, ys = scaled_reference(data[("build", "avl_random")], lambda n: n * math.log2(n))
        reference(ax, xs, ys, "∼ n log n", dy=-10)
    if data[("build", "plain_sorted")]:
        xs, ys = scaled_reference(data[("build", "plain_sorted")], lambda n: n * n)
        reference(ax, xs, ys, "∼ n²")

    ax.set_yscale("log")
    setup_n_axis(ax)
    ax.set_ylabel("время построения, с")
    ax.set_title("Построение дерева вставкой n элементов")
    subtitle(ax, "Все n вставок. Теоретический рост для AVL — n log n, для цепочки BST — n²")
    ax.legend(loc="upper left")
    save(fig, "build.png")


def max_avl_height(n):
    # Минимальное число узлов AVL высоты h: N(h) = 1 + N(h-1) + N(h-2).
    height, previous, current = 0, 0, 1
    while current <= n:
        height += 1
        previous, current = current, 1 + previous + current
    return height


def plot_height(data):
    fig, ax = plt.subplots(figsize=(8.6, 5.2))
    series = [
        (("build", "avl_random"), 0, "AVL, случайные"),
        (("build", "avl_sorted"), 1, "AVL, отсортированные"),
        (("build", "plain_random"), 2, "обычное, случайные"),
    ]
    xs_all = []
    for key, slot, label in series:
        points = data[key]
        if not points:
            continue
        xs = [n for n, _, _ in points]
        ax.plot(xs, [h for _, _, h in points], color=SERIES[slot], marker="o", label=label,
                markeredgecolor=SURFACE, markeredgewidth=1.2, zorder=3)
        xs_all = max(xs_all, xs, key=len)

    if xs_all:
        # Идеально заполненное дерево высоты h вмещает 2^h - 1 узлов, поэтому ниже
        # ⌈log₂(n+1)⌉ высота быть не может ни у какого дерева из n узлов
        reference(ax, xs_all, [math.ceil(math.log2(n + 1)) for n in xs_all], "⌈log₂(n+1)⌉ — меньше нельзя", dy=-8)
        reference(ax, xs_all, [max_avl_height(n) for n in xs_all], "макс. высота AVL", dy=8)

    setup_n_axis(ax)
    ax.set_ylim(bottom=0)
    ax.set_ylabel("высота дерева, узлы")
    ax.set_title("Высота дерева")
    subtitle(ax, "Горизонтальная ось логарифмическая. У цепочки BST высота равна n")
    ax.legend(loc="upper left")
    save(fig, "height.png")


def plot_search(data):
    fig, ax = plt.subplots(figsize=(8.6, 5.2))
    series = [
        (("search", "avl"), 0, "AVL"),
        (("search", "plain"), 2, "обычное, построено из случайных"),
        (("search", "plain_sorted"), 3, "обычное, построено из отсортированных"),
    ]
    for key, slot, label in series:
        if data[key]:
            line(ax, data[key], slot, label, per_element=True, scale=1e9)

    ax.set_yscale("log")
    setup_n_axis(ax)
    ax.set_ylabel("среднее время поиска, нс")
    ax.set_title("Поиск элемента (Contains)")
    subtitle(ax, "Ищем все n ключей в случайном порядке. Обе оси логарифмические")
    ax.legend(loc="upper right")
    save(fig, "search.png")


def plot_ops(data):
    fig, ax = plt.subplots(figsize=(8.6, 5.2))
    series = [
        (("build", "avl_random"), 0, "Вставка при построении"),
        (("search", "avl"), 1, "Поиск в готовом дереве"),
        (("remove", "avl"), 2, "Удаление до пустого дерева"),
        (("ops", "get_index"), 3, "Get(i) по порядку"),
    ]
    for key, slot, label in series:
        points = data[key]
        if points:
            line(ax, points, slot, label, per_element=True, scale=1e9)

    setup_n_axis(ax)
    ax.set_ylim(bottom=0)
    ax.set_ylabel("время серии / n, нс")
    ax.set_title("Операции AVL-дерева, среднее за серию")
    subtitle(ax, "n — конечный размер при построении и начальный при удалении")
    ax.legend(loc="upper left")
    save(fig, "ops.png")


def plot_search_comparisons(path):
    if not path.exists():
        return
    data = defaultdict(list)
    with path.open(newline="") as file:
        for row in csv.DictReader(file):
            n = int(row["n"])
            mean = int(row["total_comparisons"]) / int(row["queries"])
            data[row["variant"]].append((n, mean))
    if not data["avl"] or not data["plain_sorted"]:
        sys.exit(f"{path}: нужны замеры AVL и обычного BST на отсортированном входе.")

    fig, axes = plt.subplots(1, 2, figsize=(10.5, 4.6), gridspec_kw={"width_ratios": [1.2, 1]})
    panels = [
        ("avl", 0, "AVL, случайный порядок вставки"),
        ("plain_sorted", 3, "Обычное BST, вставка по возрастанию"),
    ]
    for ax, (variant, slot, title) in zip(axes, panels):
        xs, ys = zip(*sorted(data[variant]))
        if variant == "avl":
            anchor = len(xs) // 2
            factor = ys[anchor] / math.log2(xs[anchor] + 1)
            guide = [xs[0] * (xs[-1] / xs[0]) ** (i / 300) for i in range(301)]
            ax.plot(guide, [factor * math.log2(n + 1) for n in guide],
                    color=REFERENCE, linestyle="--", label="c · log₂(n + 1)")
        ax.plot(xs, ys, color=SERIES[slot], marker="o", label="Замер",
                markeredgecolor=SURFACE, markeredgewidth=1.2, zorder=3)
        ax.set_title(title, fontsize=10.5, pad=8)
        ax.set_xlabel("число узлов n")
        ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:,.0f}".replace(",", " ")))
        ax.legend(loc="lower right" if variant == "avl" else "upper left")
    axes[0].set_ylabel("сравнений ключей на поиск")
    fig.suptitle("Поиск Contains(): число сравнений", x=0.02, ha="left",
                 fontsize=13, fontweight="bold")
    fig.text(0.02, 0.88, "Среднее по всем ключам дерева. Обе оси линейные, шкалы панелей различаются",
             color=TEXT_SECONDARY, fontsize=9.5)
    fig.tight_layout(rect=(0, 0, 1, 0.86))
    fig.savefig(PLOTS / "search_comparisons.png", dpi=150)
    plt.close(fig)
    print(f"  {PLOTS / 'search_comparisons.png'}")


def plot_traverse(data):
    # Две панели с общей логарифмической осью y для разных порядков вставки.
    fig, axes = plt.subplots(1, 2, figsize=(11.5, 5.4), sharey=True)
    panels = [
        ("", "Вставка в случайном порядке"),
        ("_ordered", "Вставка по возрастанию"),
    ]
    series = [
        ("iterator", 0, "итератор (for по дереву)"),
        ("traverse", 1, "Traverse (свой стек)"),
        ("thread_build", 2, "Thread — построение прошивки"),
        ("threaded", 3, "обход по прошивке ЛКП"),
    ]
    for ax, (suffix, title) in zip(axes, panels):
        for variant, slot, label in series:
            points = data[("traverse", variant + suffix)]
            if points:
                line(ax, points, slot, label, per_element=True, scale=1e9)
        setup_n_axis(ax)
        ax.set_yscale("log")
        ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
        ax.set_title(title, fontsize=10.5, pad=8)
    axes[0].set_ylabel("время на один элемент, нс")
    axes[0].legend(loc="upper left")
    fig.suptitle("Обход всех n элементов AVL-дерева", x=0.01, ha="left",
                 fontsize=13, fontweight="bold", color=TEXT)
    fig.text(0.01, 0.88, "Каждая операция обрабатывает все n узлов за O(n). На графике — время, делённое на n",
             ha="left", color=TEXT_SECONDARY, fontsize=9.5)
    fig.tight_layout(rect=(0, 0, 1, 0.86))
    path = PLOTS / "traverse.png"
    fig.savefig(path, dpi=150)
    plt.close(fig)
    print(f"  {path}")


def main():
    data = load(RESULTS / "benchmarks.csv")
    if not data:
        sys.exit(f"нет {RESULTS / 'benchmarks.csv'} - сначала ./build-release/benchmarks")
    check_timing_data(data)
    # 10^8 (если запускали benchmarks --huge) - продолжение тех же линий
    for key, points in load(RESULTS / "huge.csv").items():
        data[key] = sorted(data[key] + points)

    PLOTS.mkdir(parents=True, exist_ok=True)
    print("Графики:")
    plot_build(data)
    plot_height(data)
    plot_search(data)
    plot_search_comparisons(RESULTS / "search_comparisons.csv")
    plot_ops(data)
    plot_traverse(data)


if __name__ == "__main__":
    main()
