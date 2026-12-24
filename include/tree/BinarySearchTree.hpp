#pragma once

#include <concepts> // std::convertible_to, std::same_as
#include <cstddef> // std::size_t
#include <functional> // std::function
#include <limits> // std::numeric_limits
#include <memory>  // std::unique_ptr, std::make_unique
#include <utility> // std::move, std::swap
#include <variant> // std::variant, std::get_if
#include <optional> // std::optional
#include <ostream> // std::ostream
#include <stdexcept> // std::logic_error
#include <string> // std::string
#include <type_traits> // std::is_same_v

#include "lab2_files/DynamicArray.hpp"
#include "lab2_files/Exceptions.hpp"
#include "lab2_files/ICollection.hpp"
#include "lab2_files/IEnumerable.hpp"
#include "tree/BSTEnumerator.hpp"
#include "tree/TreeExceptions.hpp"
#include "tree/TreeFormat.hpp"
#include "tree/TreeParser.hpp"
#include "tree/Traversal.hpp"
#include "tree/ValueIo.hpp"

enum class Balancing {
    kNone, 
    kAvl, 
};

template <typename T, typename TValue = void>
class BinarySearchTree; //TODO: Что это и зачем это надо? 

template <typename T>
class BinarySearchTree<T, void> : public ICollection<T>, public IEnumerable<T> {
public:
    struct BSTNode;

private:
    class NodeLink {
    public:
        BSTNode* get() const;

        explicit operator bool() const;
        BSTNode* operator->() const;

        NodeLink& operator=(std::unique_ptr<BSTNode> child) noexcept;

        bool IsThread() const;

        BSTNode* GetThread() const;

        void SetThreadIfEmpty(BSTNode* node) noexcept;

        void ClearThread() noexcept;

    private:
        std::variant<std::unique_ptr<BSTNode>, BSTNode*> pointer_;
    };

public:
    struct BSTNode {
        explicit BSTNode(const T& new_value);

        const T& GetValue() const;
        const BSTNode* GetLeft() const;
        const BSTNode* GetRight() const;
        bool IsLeftThread() const;
        bool IsRightThread() const;
        const BSTNode* GetLeftThread() const;
        const BSTNode* GetRightThread() const;

    private:
        friend class BinarySearchTree<T>;

        T value;
        NodeLink left;
        NodeLink right;
        int height = 1;
        unsigned long size = 1;
    };

    using Node = BSTNode;
    // Принимает текущий корень и каждый раз создаёт новый перечислитель.
    using EnumeratorFactory = std::function<std::unique_ptr<IEnumerator<T>>(const Node*)>;
    static constexpr std::size_t kNotFound = static_cast<std::size_t>(-1);

    explicit BinarySearchTree(Balancing balancing = Balancing::kAvl,
                              EnumeratorFactory factory = {});

    BinarySearchTree(const BinarySearchTree<T>& other);

    BinarySearchTree(BinarySearchTree<T>&& other) noexcept;

    BinarySearchTree<T>& operator=(const BinarySearchTree<T>& other);

    BinarySearchTree<T>& operator=(BinarySearchTree<T>&& other) noexcept;

    ~BinarySearchTree() override;

    // ---------- Информация (IsEmpty берётся из ICollection) ----------
    unsigned long GetCount() const override;
    Balancing GetBalancing() const;

    unsigned long GetHeight() const;

    // Корень для чтения структуры и прошивающих ссылок.
    const BSTNode* GetRoot() const;

    // ---------- Поиск ----------
    bool Contains(const T& value) const;

    const T& Find(const T& value) const;

    // ---------- Доступ по индексу (ICollection) ----------

    const T& Get(std::size_t index) const override;

    std::size_t IndexOf(const T& value) const;

    // ---------- Обходы ----------

    template <typename Func>
    void Traverse(TraversalOrder order, Func visit) const;

    DynamicArray<T> ToArray(TraversalOrder order = TraversalOrder::kLNR) const;

    // Итератор для IEnumerable. Цикл for (const T& x : tree).
    IEnumerator<T>* GetEnumerator() const override;

    // ---------- Прошивка ----------

    void Thread(TraversalOrder order);

    bool IsThreaded() const;

    TraversalOrder GetThreadOrder() const;

    template <typename Func>
    void TraverseThreaded(Func visit) const;

    template <typename U = T, typename Func>
        requires requires (Func& func, const T& value) {
            { func(value) } -> std::convertible_to<U>;
        }
    BinarySearchTree<U> Map(
        Func func,
        typename BinarySearchTree<U>::EnumeratorFactory factory = {}) const;

    template <typename Func>
        requires requires (Func& predicate, const T& value) {
            { predicate(value) } -> std::same_as<bool>;
        }
    BinarySearchTree<T> Where(Func predicate) const;

    template <typename T2, typename Func>
        requires requires (Func& func, const T& value, T2& accumulator) {
            { func(value, accumulator) } -> std::convertible_to<T2>;
            accumulator = func(value, accumulator);
        }
    T2 Reduce(Func func, T2 initial, TraversalOrder order = TraversalOrder::kLNR) const;

    // ---------- Сохранение в строку и чтение из строки ----------

    std::string ToFormattedString(
        const std::string& format = kDefaultTreeFormat) const;

    static BinarySearchTree<T> FromString( 
        const std::string& text,
        Balancing balancing = Balancing::kAvl,
        EnumeratorFactory factory = {});

    static BinarySearchTree<T> FromString(
        const std::string& text,
        const std::string& format,
        Balancing balancing = Balancing::kAvl,
        EnumeratorFactory factory = {});

    // ---------- Поддеревья ----------

    BinarySearchTree<T> ExtractSubtree(const T& value) const;

    bool ContainsSubtree(const BinarySearchTree<T>& pattern) const;

    // ---------- Слияние ----------

    unsigned long Merge(const BinarySearchTree<T>& other);

    // ---------- Операторы ----------

    const T& operator[](std::size_t index) const;

    BinarySearchTree<T>& operator+=(const T& value);

    BinarySearchTree<T>& operator-=(const T& value);

    BinarySearchTree<T>& operator+=(const BinarySearchTree<T>& other);

    // Разность множеств: удалить все ключи из other, которые есть в текущем дереве.
    BinarySearchTree<T>& operator-=(const BinarySearchTree<T>& other);

    BinarySearchTree<T> operator+(const T& value) const;

    BinarySearchTree<T> operator-(const T& value) const;

    // ---------- Изменение ----------

    bool Insert(const T& value);

    bool Remove(const T& value);

    void Clear() noexcept;

    void Swap(BinarySearchTree<T>& other) noexcept;

    // ---------- Печать структуры ----------

    // Корень выводится первым, затем левая и правая ветви с метками L и R.
    void PrintStructure(std::ostream& out) const;

    template <typename Label>
    void PrintStructure(std::ostream& out, Label label) const;

    bool IsValid() const;

private:
    // Удаляем прошивающие ссылки до изменения структуры и освобождения узлов.
    void Unthread();

    static bool IsRightFirst(TraversalOrder order);

    template <typename NodePtr>
    static auto& LinkForSide(NodePtr node, bool right);

    static const Node* FirstInSubtree(const Node* node, TraversalOrder order);

    // Поиск родителя используется в обратном обходе, когда нет ссылки на преемника.
    const Node* FindParent(const Node* node) const;

    const Node* NextThreaded(const Node* node, TraversalOrder order) const;

    static bool Equivalent(const T& a, const T& b);

    static bool SameSubtrees(const Node* first, const Node* second);

    // Поиск без рекурсии: O(h).
    const Node* FindNode(const T& value) const;

    template <typename NodePtr, typename Func>
    static void TraverseNodes(NodePtr root, const TraversalSteps& steps, Func visit);

    using Link = NodeLink*;

    class AncestorPath { 
    public:
        void Push(Link link);

        Link Pop();

        bool IsEmpty() const;

    private:
        static constexpr unsigned long kInlineCount = 64;
        Link links_[kInlineCount];
        unsigned long count_ = 0;
        DynamicArray<Link> overflow_;
    };

    Link LocateLink(NodeLink& root, const T& value, AncestorPath& path);

    void RepairPath(AncestorPath& path);

    bool InsertInto(NodeLink& root, const T& value);

    bool RemoveFrom(NodeLink& root, const T& value);

    NodeLink DetachMin(NodeLink& root);

    // ---------- AVL: высоты, баланс, повороты ----------

    static int Height(const Node* node);

    static unsigned long Size(const Node* node);

    static void UpdateNode(Node* node);

    static int BalanceFactor(const Node* node);

    static void RotateRight(NodeLink& node);

    static void RotateLeft(NodeLink& node);

    void Rebalance(NodeLink& node);

    // ---------- Вспомогательное ----------

    static void CopyNodes(const Node* source, NodeLink& destination);

    static void PrintNodeLabel(std::ostream& out, const std::string& label);

    template <typename Label>
    static void PrintBranch(std::ostream& out, const Node* node, char side, bool is_last, Label& label);

    NodeLink root_;
    unsigned long size_ = 0;
    Balancing balancing_ = Balancing::kAvl;
    std::optional<TraversalOrder> thread_order_;
    // Node* thread_head_ = nullptr;
    // TraversalOrder thread_order_ = TraversalOrder::kLNR;
    // bool is_threaded_ = false;
    EnumeratorFactory enumerator_factory_ = &MakeInOrderEnumerator<T, Node>;
};

// ========== Свободные операторы ==========

template <typename T>
BinarySearchTree<T> operator+(const BinarySearchTree<T>& a, const BinarySearchTree<T>& b);

template <typename T>
BinarySearchTree<T> operator-(const BinarySearchTree<T>& a, const BinarySearchTree<T>& b);

template <typename T>
bool operator==(const BinarySearchTree<T>& a, const BinarySearchTree<T>& b);

template <typename T>
bool operator!=(const BinarySearchTree<T>& a, const BinarySearchTree<T>& b);

template <typename T>
std::ostream& operator<<(std::ostream& out, const BinarySearchTree<T>& tree);

#include "BinarySearchTree.tpp"
#include "BinarySearchTreeSerialization.tpp"
#include "BinarySearchTreeKeyed.tpp"
