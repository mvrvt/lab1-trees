#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>

// Вариант BinarySearchTree<TKey, TValue> для поиска по отдельному ключу.
// Узлы и алгоритмы берутся из BinarySearchTree<T>.
template <typename TKey, typename TValue>
class BinarySearchTree {
private:
    struct Entry {
        TKey key;
        std::optional<TValue> value;

        // При поиске и удалении нужен только ключ. В узлах значение всегда задано.
        explicit Entry(const TKey& new_key) : key(new_key) {
            RequireFiniteValue(key);
        }

        Entry(const TKey& new_key, const TValue& new_value) : Entry(new_key) {
            value.emplace(new_value);
        }

        bool operator<(const Entry& other) const { return key < other.key; }
    };

public:
    explicit BinarySearchTree(Balancing balancing = Balancing::kAvl) : tree_(balancing) {}

    unsigned long GetCount() const { return tree_.GetCount(); }

    bool ContainsKey(const TKey& key) const { return tree_.Contains(Entry(key)); }

    const TValue& Get(const TKey& key) const {
        return tree_.Find(Entry(key)).value.value();
    }

    void Add(const TKey& key, const TValue& value) {
        if (!tree_.Insert(Entry(key, value)))
            throw std::invalid_argument("ключ уже существует");
    }

    void Remove(const TKey& key) {
        if (!tree_.Remove(Entry(key)))
            throw ElementNotFound("ключ не найден");
    }

    template <typename Func>
    void ForEach(Func visit) const {
        tree_.Traverse(TraversalOrder::kLNR, [&visit](const Entry& entry) {
            visit(entry.key, entry.value.value());
        });
    }

    void PrintStructure(std::ostream& out) const {
        PrintStructure(out, [](const TKey& key, const TValue&) { return ToText(key); });
    }

    template <typename Label>
    void PrintStructure(std::ostream& out, Label label) const {
        tree_.PrintStructure(out, [&label](const Entry& entry) {
            return label(entry.key, entry.value.value());
        });
    }

private:
    BinarySearchTree<Entry> tree_;
};
