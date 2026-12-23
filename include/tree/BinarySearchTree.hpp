#pragma once

#include <cstddef> // std::size_t
#include <memory>  // std::unique_ptr, std::make_unique
#include <utility> // std::move, std::swap
#include <variant> // std::variant, std::get_if
#include <optional> // std::optional
#include <ostream> // std::ostream
#include <string> // std::string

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
class BinarySearchTree;

template <typename T>
class BinarySearchTree<T, void> : public ICollection<T>, public IEnumerable<T> {
public:
    struct BSTNode;

private:
    // Одна связь хранит либо владеющий указатель на потомка, либо прошивку.
    class NodeLink {
    public:
        BSTNode* get() const {
            const auto* child = std::get_if<std::unique_ptr<BSTNode>>(&pointer_);
            return child ? child->get() : nullptr;
        }

        explicit operator bool() const { return get() != nullptr; }
        BSTNode* operator->() const { return get(); }

        NodeLink& operator=(std::unique_ptr<BSTNode> child) noexcept {
            pointer_ = std::move(child);
            return *this;
        }

        bool IsThread() const { return std::holds_alternative<BSTNode*>(pointer_); }

        BSTNode* GetThread() const {
            const auto* thread = std::get_if<BSTNode*>(&pointer_);
            return thread ? *thread : nullptr;
        }

        void SetThread(BSTNode* node) noexcept { pointer_ = node; }

        void ClearThread() noexcept {
            if (IsThread())
                pointer_ = std::unique_ptr<BSTNode>();
        }

    private:
        std::variant<std::unique_ptr<BSTNode>, BSTNode*> pointer_;
    };

public:
    struct BSTNode {
        explicit BSTNode(const T& new_value) : value(new_value) {}

        const T& GetValue() const { return value; }
        const BSTNode* GetLeft() const { return left.get(); }
        const BSTNode* GetRight() const { return right.get(); }
        bool IsLeftThread() const { return left.IsThread(); }
        bool IsRightThread() const { return right.IsThread(); }
        const BSTNode* GetLeftThread() const { return left.GetThread(); }
        const BSTNode* GetRightThread() const { return right.GetThread(); }

    private:
        friend class BinarySearchTree<T>;

        T value;
        NodeLink left;
        NodeLink right;
        int height = 1;
        std::size_t size = 1;
    };

    using Node = BSTNode;
    static constexpr std::size_t kNotFound = static_cast<std::size_t>(-1);

    explicit BinarySearchTree(Balancing balancing = Balancing::kAvl) : balancing_(balancing) {}

    BinarySearchTree(const BinarySearchTree<T>& other)
        : BinarySearchTree(other.balancing_) {
        CopyNodes(other.root_.get(), root_);
        size_ = other.size_;
        if (other.is_threaded_)
            Thread(other.thread_order_);
    }

    BinarySearchTree(BinarySearchTree<T>&& other) noexcept
        : root_(std::move(other.root_)), size_(other.size_), balancing_(other.balancing_),
          thread_head_(other.thread_head_), thread_order_(other.thread_order_),
          is_threaded_(other.is_threaded_) {
        other.size_ = 0;
        other.ResetThreading();
    }

    BinarySearchTree<T>& operator=(const BinarySearchTree<T>& other) {
        if (this != &other) {
            BinarySearchTree<T> copy(other);
            Swap(copy);
        }
        return *this;
    }

    BinarySearchTree<T>& operator=(BinarySearchTree<T>&& other) noexcept {
        if (this != &other) {
            Clear();
            Swap(other);
        }
        return *this;
    }

    ~BinarySearchTree() override { Clear(); }

    // ---------- Информация (IsEmpty берётся из ICollection) ----------
    std::size_t GetCount() const override { return size_; }
    Balancing GetBalancing() const { return balancing_; }

    std::size_t GetHeight() const { return static_cast<std::size_t>(Height(root_.get())); }

    // Корень для чтения структуры и прошивающих ссылок.
    const BSTNode* GetRoot() const { return root_.get(); }

    // ---------- Поиск ----------
    bool Contains(const T& value) const { return FindNode(value) != nullptr; }

    const T& Find(const T& value) const {
        const Node* node = FindNode(value);
        if (node == nullptr)
            throw ElementNotFound("BinarySearchTree::Find: element not found");
        return node->value;
    }

    const T& GetMin() const {
        CheckNotEmpty();
        const Node* node = root_.get();
        while (node->left)
            node = node->left.get();
        return node->value;
    }

    const T& GetMax() const {
        CheckNotEmpty();
        const Node* node = root_.get();
        while (node->right)
            node = node->right.get();
        return node->value;
    }

    // ---------- Доступ по индексу (ICollection) ----------

    const T& Get(std::size_t index) const override {
        if (index >= size_)
            throw IndexOutOfRange("BinarySearchTree::Get: index out of range");
        const Node* node = root_.get();
        while (true) {
            std::size_t left_size = Size(node->left.get());
            if (index < left_size) {
                node = node->left.get(); 
            } else if (index == left_size) {
                return node->value;
            } else {
                index -= left_size + 1; 
                node = node->right.get();
            }
        }
    }

    std::size_t IndexOf(const T& value) const {
        RequireFiniteValue(value);
        std::size_t index = 0;
        const Node* node = root_.get();
        while (node != nullptr) {
            if (value < node->value) {
                node = node->left.get();
            } else if (node->value < value) {
                index += Size(node->left.get()) + 1;
                node = node->right.get();
            } else {
                return index + Size(node->left.get());
            }
        }
        return kNotFound;
    }

    // ---------- Обходы ----------

    template <typename Func>
    void Traverse(TraversalOrder order, Func visit) const {
        const Node* root = root_.get();
        TraverseNodes(root, GetTraversalSteps(order), [&visit](const Node* node) { visit(node->value); });
    } 

    DynamicArray<T> ToArray(TraversalOrder order = TraversalOrder::kLNR) const {
        DynamicArray<T> result;
        result.Reserve(size_);
        Traverse(order, [&result](const T& value) { result.Append(value); });
        return result;
    }

    // Итератор для IEnumerable. Цикл for (const T& x : tree).
    IEnumerator<T>* GetEnumerator() const override { return new BSTEnumerator<T>(root_.get()); } //TODO: задавать как поле

    // ---------- Прошивка ----------

    void Thread(TraversalOrder order) {
        const TraversalSteps steps = GetTraversalSteps(order);
        const bool right_first = IsRightFirst(order);
        Node* first = nullptr;
        Node* previous = nullptr;

        TraverseNodes(root_.get(), steps, [&](Node* node) {
            auto& predecessor = LinkForSide(node, right_first);
            if (!predecessor)
                predecessor.SetThread(previous);

            if (previous) {
                auto& successor = LinkForSide(previous, !right_first);
                if (!successor)
                    successor.SetThread(node);
            } else {
                first = node;
            }
            previous = node;
        });

        if (previous) {
            auto& successor = LinkForSide(previous, !right_first);
            if (!successor)
                successor.SetThread(nullptr);
        }

        thread_head_ = first;
        thread_order_ = order;
        is_threaded_ = true;
    }

    bool IsThreaded() const { return is_threaded_; }

    TraversalOrder GetThreadOrder() const {
        CheckThreaded();
        return thread_order_;
    }

    template <typename Func>
    void TraverseThreaded(Func visit) const {
        CheckThreaded();
        for (const Node* node = thread_head_; node; node = NextThreaded(node))
            visit(node->value);
    }

    template <typename Func>
    void TraverseThreadedFrom(const T& start, Func visit) const {
        CheckThreaded();
        const Node* node = FindNode(start);
        if (!node)
            throw ElementNotFound("BinarySearchTree::TraverseThreadedFrom: element not found");
        for (; node; node = NextThreaded(node))
            visit(node->value);
    }

    template <typename U = T, typename Func>
    BinarySearchTree<U> Map(Func func) const {
        BinarySearchTree<U> result(balancing_);
        Traverse(TraversalOrder::kNLR, [&result, &func](const T& value) { result.Insert(func(value)); });
        return result;
    }

    template <typename Func>
    BinarySearchTree<T> Where(Func predicate) const { //TODO: Ставить явное ограничение на функцию
        BinarySearchTree<T> result(balancing_);
        Traverse(TraversalOrder::kNLR, [&result, &predicate](const T& value) {
            if (predicate(value))
                result.Insert(value);
        });
        return result;
    }

    template <typename T2, typename Func>
    T2 Reduce(Func func, T2 initial, TraversalOrder order = TraversalOrder::kLNR) const {
        T2 accumulator = std::move(initial);
        Traverse(order, [&accumulator, &func](const T& value) { accumulator = func(value, accumulator); });
        return accumulator;
    }

    // ---------- Сохранение в строку и чтение из строки ----------

    std::string ToFormattedString(
        const std::string& format = kDefaultTreeFormat) const;

    static BinarySearchTree<T> FromString( 
        const std::string& text,
        Balancing balancing = Balancing::kAvl);

    static BinarySearchTree<T> FromString(
        const std::string& text,
        const std::string& format,
        Balancing balancing = Balancing::kAvl);

    // ---------- Поддеревья ----------

    BinarySearchTree<T> ExtractSubtree(const T& value) const {
        const Node* node = FindNode(value);
        if (node == nullptr)
            throw ElementNotFound("BinarySearchTree::ExtractSubtree: element not found");
        BinarySearchTree<T> result(balancing_);
        CopyNodes(node, result.root_);
        result.size_ = node->size;
        return result;
    }

    
    bool ContainsSubtree(const BinarySearchTree<T>& pattern) const {
        if (!pattern.root_)
            return true;
        const Node* candidate = FindNode(pattern.root_->value);
        if (candidate == nullptr || candidate->size != pattern.size_)
            return false; // размеры в узлах есть - разное число узлов видно сразу
        return SameSubtrees(candidate, pattern.root_.get());
    }

    // ---------- Слияние ----------

    std::size_t Merge(const BinarySearchTree<T>& other) {
        if (&other == this)
            return 0; 
        std::size_t added = 0;
        other.Traverse(TraversalOrder::kNLR, [this, &added](const T& value) {
            if (Insert(value))
                ++added;
        });
        return added;
    }

    // ---------- Операторы ----------

    const T& operator[](std::size_t index) const {
        return Get(index);
    }

    BinarySearchTree<T>& operator+=(const T& value) {
        Insert(value);
        return *this;
    }

    BinarySearchTree<T>& operator-=(const T& value) {
        Remove(value);
        return *this;
    }

    BinarySearchTree<T>& operator+=(const BinarySearchTree<T>& other) {
        Merge(other);
        return *this;
    }

    // Разность множеств: удалить все ключи из other, которые есть в текущем дереве.
    BinarySearchTree<T>& operator-=(const BinarySearchTree<T>& other) {
        if (&other == this) {
            Clear();
        } else {
            other.Traverse(TraversalOrder::kNLR, [this](const T& value) { Remove(value); });
        }
        return *this;
    }

    BinarySearchTree<T> operator+(const T& value) const {
        BinarySearchTree<T> result(*this);
        result += value;
        return result;
    }

    BinarySearchTree<T> operator-(const T& value) const {
        BinarySearchTree<T> result(*this);
        result -= value;
        return result;
    }

    // ---------- Изменение ----------

    bool Insert(const T& value) {
        RequireFiniteValue(value);
        const bool inserted = InsertInto(root_, value);
        if (inserted)
            ++size_;
        return inserted;
    }

    bool Remove(const T& value) {
        RequireFiniteValue(value);
        const bool removed = RemoveFrom(root_, value);
        if (removed)
            --size_;
        return removed;
    }

    void Clear() noexcept {
        ResetThreading();
        while (root_) {
            root_->left.ClearThread();
            root_->right.ClearThread();
            if (root_->left) {
                // Поворот переносит правую связь левого потомка.
                root_->left->right.ClearThread();
                RotateRight(root_);
            } else {
                auto next = std::move(root_->right);
                root_ = std::move(next);
            }
        }
        size_ = 0;
    }

    void Swap(BinarySearchTree<T>& other) noexcept {
        std::swap(root_, other.root_);
        std::swap(size_, other.size_);
        std::swap(balancing_, other.balancing_);
        std::swap(thread_head_, other.thread_head_);
        std::swap(thread_order_, other.thread_order_);
        std::swap(is_threaded_, other.is_threaded_);
    }

    // ---------- Печать структуры ----------

    // Корень выводится первым, затем левая и правая ветви с метками L и R.
    void PrintStructure(std::ostream& out) const {
        PrintStructure(out, [](const T& value) { return ToText(value); });
    }

    template <typename Label>
    void PrintStructure(std::ostream& out, Label label) const {
        if (!root_) {
            out << "(empty)\n";
            return;
        }
        PrintNodeLabel(out, label(root_->value));
        if (root_->left)
            PrintBranch(out, root_->left.get(), 'L', !root_->right, label);
        if (root_->right)
            PrintBranch(out, root_->right.get(), 'R', true, label);
    }

    bool IsValid() const {
        DynamicArray<const Node*> pending;
        const Node* node = root_.get();
        const Node* previous = nullptr;
        std::size_t count = 0;
        while (node || !pending.IsEmpty()) {
            while (node) {
                pending.Append(node);
                node = node->left.get();
            }
            node = pending.GetLast();
            pending.RemoveLast();
            if (previous && !(previous->value < node->value))
                return false;

            const int left_height = Height(node->left.get());
            const int right_height = Height(node->right.get());
            const int expected_height = 1 + (left_height > right_height ? left_height : right_height);
            if (node->height != expected_height ||
                node->size != 1 + Size(node->left.get()) + Size(node->right.get()))
                return false;
            const int difference = left_height - right_height;
            if (balancing_ == Balancing::kAvl && (difference < -1 || difference > 1))
                return false;

            ++count;
            previous = node;
            node = node->right.get();
        }
        return count == size_;
    }

private:
    void CheckNotEmpty() const {
        if (size_ == 0)
            throw EmptyCollection("BinarySearchTree: tree is empty");
    }

    void CheckThreaded() const {
        if (!is_threaded_)
            throw TreeNotThreaded("BinarySearchTree: tree is not threaded (call Thread first)");
    }

    void ResetThreading() noexcept {
        thread_head_ = nullptr;
        is_threaded_ = false;
    }

    // Удаляем прошивающие ссылки до изменения структуры и освобождения узлов.
    void Unthread() {
        if (!is_threaded_)
            return;
        TraverseNodes(root_.get(), GetTraversalSteps(TraversalOrder::kNLR), [](Node* node) {
            node->left.ClearThread();
            node->right.ClearThread();
        });
        ResetThreading();
    }

    static bool IsRightFirst(TraversalOrder order) {
        return order == TraversalOrder::kNRL ||
               order == TraversalOrder::kRNL ||
               order == TraversalOrder::kRLN;
    }

    template <typename NodePtr>
    static auto& LinkForSide(NodePtr node, bool right) {
        return right ? node->right : node->left;
    }

    // Поиск родителя используется в обратном обходе, когда нет ссылки на преемника.
    const Node* FindParent(const Node* node) const {
        const Node* parent = nullptr;
        const Node* current = root_.get();
        while (current != node) {
            parent = current;
            current = node->value < current->value ? current->left.get() : current->right.get();
        }
        return parent;
    }

    const Node* NextThreaded(const Node* node) const {
        const bool right_first = IsRightFirst(thread_order_);
        const auto& first = LinkForSide(node, right_first);
        const auto& second = LinkForSide(node, !right_first);

        // Прямой обход: сначала первый потомок, затем второй потомок или прошивка.
        if (thread_order_ == TraversalOrder::kNLR || thread_order_ == TraversalOrder::kNRL) {
            if (first)
                return first.get();
            return second ? second.get() : second.GetThread();
        }

        if (second.IsThread())
            return second.GetThread();

        // Симметричный обход: первый узел второго поддерева.
        if (thread_order_ == TraversalOrder::kLNR || thread_order_ == TraversalOrder::kRNL) {
            node = second.get();
            while (LinkForSide(node, right_first))
                node = LinkForSide(node, right_first).get();
            return node;
        }

        // Обратный обход: родитель или первый лист его ещё не посещённого поддерева.
        const Node* parent = FindParent(node);
        if (!parent)
            return nullptr;
        const auto& sibling = LinkForSide(parent, !right_first);
        if (!sibling || sibling.get() == node)
            return parent;

        node = sibling.get();
        while (LinkForSide(node, right_first) || LinkForSide(node, !right_first)) {
            const auto& child = LinkForSide(node, right_first);
            node = child ? child.get() : LinkForSide(node, !right_first).get();
        }
        return node;
    }

    static bool Equivalent(const T& a, const T& b) { return !(a < b) && !(b < a); }

    static bool SameSubtrees(const Node* first, const Node* second) {
        struct NodePair {
            const Node* first;
            const Node* second;
        };
        DynamicArray<NodePair> stack;
        stack.Append(NodePair{first, second});
        while (!stack.IsEmpty()) {
            NodePair pair = stack.GetLast(); 
            stack.RemoveLast();
            if (pair.first == nullptr || pair.second == nullptr) {
                if (pair.first != pair.second)
                    return false; 
                continue;
            }
            if (pair.first->size != pair.second->size || !Equivalent(pair.first->value, pair.second->value))
                return false;
            stack.Append(NodePair{pair.first->left.get(), pair.second->left.get()});
            stack.Append(NodePair{pair.first->right.get(), pair.second->right.get()});
        }
        return true;
    }

    // Поиск без рекурсии: O(h).
    const Node* FindNode(const T& value) const {
        RequireFiniteValue(value);
        const Node* node = root_.get();
        while (node != nullptr) {
            if (value < node->value)
                node = node->left.get();
            else if (node->value < value)
                node = node->right.get();
            else
                return node;
        }
        return nullptr;
    }

    template <typename NodePtr, typename Func>
    static void TraverseNodes(NodePtr root, const TraversalSteps& steps, Func visit) {
        struct Frame {
            NodePtr node = nullptr;
            int done_steps = 0;
        };

        DynamicArray<Frame> stack;
        if (root != nullptr) {
            // Весь стек выделяется до первого visit (в том числе при Thread/Unthread).
            stack.Reserve(static_cast<std::size_t>(root->height));
            stack.Append(Frame{root, 0});
        }
        while (!stack.IsEmpty()) {
            Frame& top = stack.GetLast();
            if (top.done_steps == 3) {
                stack.RemoveLast(); 
                continue;
            }
            NodePtr node = top.node;
            TraversalStep step = steps.steps[top.done_steps];
            ++top.done_steps;

            if (step == TraversalStep::kNode)
                visit(node);
            else if (step == TraversalStep::kLeft && node->left)
                stack.Append(Frame{node->left.get(), 0});
            else if (step == TraversalStep::kRight && node->right)
                stack.Append(Frame{node->right.get(), 0});
        }
    }

    using Link = NodeLink*;

    class AncestorPath { 
    public:
        void Push(Link link) {
            if (count_ < kInlineCount)
                links_[count_] = link;
            else
                overflow_.Append(link);
            ++count_;
        }

        Link Pop() {
            --count_;
            if (count_ < kInlineCount)
                return links_[count_];
            Link link = overflow_.GetLast();
            overflow_.RemoveLast();
            return link;
        }

        bool IsEmpty() const { return count_ == 0; }

    private:
        static constexpr std::size_t kInlineCount = 64;
        Link links_[kInlineCount];
        std::size_t count_ = 0;
        DynamicArray<Link> overflow_;
    };

    Link LocateLink(NodeLink& root, const T& value, AncestorPath& path) {
        Link link = &root;
        while (*link) {
            Node* node = link->get();
            Link child;
            if (value < node->value)
                child = &node->left; 
            else if (node->value < value)
                child = &node->right;
            else
                break;
            path.Push(link);
            link = child;
        }
        return link;
    }

    void RepairPath(AncestorPath& path) {
        while (!path.IsEmpty())
            Rebalance(*path.Pop());
    }

    bool InsertInto(NodeLink& root, const T& value) {
        AncestorPath path;
        Link link = LocateLink(root, value, path);
        if (*link)
            return false;
        auto child = std::make_unique<Node>(value);
        Unthread();
        *link = std::move(child);
        RepairPath(path);
        return true;
    }

    bool RemoveFrom(NodeLink& root, const T& value) {
        AncestorPath path;
        auto& node = *LocateLink(root, value, path);
        if (!node)
            return false;

        Unthread();
        if (!node->left || !node->right) {
            auto child = node->left ? std::move(node->left) : std::move(node->right);
            node = std::move(child);
        } else {
            auto successor = DetachMin(node->right);
            successor->left = std::move(node->left);
            successor->right = std::move(node->right);
            node = std::move(successor);
            Rebalance(node);
        }
        RepairPath(path);
        return true;
    }

    NodeLink DetachMin(NodeLink& root) {
        AncestorPath path;
        Link link = &root;
        while ((*link)->left) {
            path.Push(link);
            link = &(*link)->left;
        }
        auto minimum = std::move(*link);
        *link = std::move(minimum->right);
        RepairPath(path);
        return minimum;
    }

    // ---------- AVL: высоты, баланс, повороты ----------

    static int Height(const Node* node) { return node ? node->height : 0; } 

    static std::size_t Size(const Node* node) { return node ? node->size : 0; }

    static void UpdateNode(Node* node) {
        int left_height = Height(node->left.get());
        int right_height = Height(node->right.get());
        node->height = 1 + (left_height > right_height ? left_height : right_height);
        node->size = 1 + Size(node->left.get()) + Size(node->right.get());
    }

    static int BalanceFactor(const Node* node) {
        return Height(node->left.get()) - Height(node->right.get());
    }

    static void RotateRight(NodeLink& node) {
        NodeLink new_root = std::move(node->left);
        node->left = std::move(new_root->right);
        UpdateNode(node.get());
        new_root->right = std::move(node);
        UpdateNode(new_root.get());
        node = std::move(new_root);
    }

    static void RotateLeft(NodeLink& node) {
        NodeLink new_root = std::move(node->right);
        node->right = std::move(new_root->left);
        UpdateNode(node.get());
        new_root->left = std::move(node);
        UpdateNode(new_root.get());
        node = std::move(new_root);
    }

    void Rebalance(NodeLink& node) {
        UpdateNode(node.get());
        if (balancing_ == Balancing::kNone)
            return;

        int balance = BalanceFactor(node.get());
        if (balance > 1) {
            if (BalanceFactor(node->left.get()) < 0)
                RotateLeft(node->left); // случай "лево-право": сначала превращаем в "лево-лево"
            RotateRight(node);          // случай "лево-лево"
        } else if (balance < -1) {
            if (BalanceFactor(node->right.get()) > 0)
                RotateRight(node->right); // случай "право-лево"
            RotateLeft(node);             // случай "право-право"
        }
    }

    // ---------- Вспомогательное ----------

    static void CopyNodes(const Node* source, NodeLink& destination) {
        struct Pending { 
            const Node* source;
            Link destination;
        };
        if (!source)
            return;
        DynamicArray<Pending> pending;
        pending.Append(Pending{source, &destination});
        while (!pending.IsEmpty()) {
            const Pending item = pending.GetLast();
            pending.RemoveLast();

            *item.destination = std::make_unique<Node>(item.source->value);
            Node* copy = item.destination->get();
            copy->height = item.source->height;
            copy->size = item.source->size;
            if (item.source->right)
                pending.Append(Pending{item.source->right.get(), &copy->right});
            if (item.source->left)
                pending.Append(Pending{item.source->left.get(), &copy->left});
        }
    }

    static void PrintNodeLabel(std::ostream& out, const std::string& label) {
        out << (label.empty() ? "\"\"" : label) << '\n';
    }

    template <typename Label>
    static void PrintBranch(std::ostream& out, const Node* node, char side, bool is_last, Label& label) {
        struct Frame {
            const Node* node;
            char side;
            bool is_last;
            std::size_t prefix_size;
        };
        std::string prefix;
        DynamicArray<Frame> pending;
        pending.Append(Frame{node, side, is_last, 0});
        while (!pending.IsEmpty()) {
            const Frame frame = pending.GetLast();
            pending.RemoveLast();
            prefix.resize(frame.prefix_size);
            out << prefix << (frame.is_last ? "`-- " : "+-- ") << frame.side << ": ";
            PrintNodeLabel(out, label(frame.node->value));

            // Вертикальная линия продолжается, если у узла есть следующая ветвь на его уровне.
            prefix += frame.is_last ? "    " : "|   ";
            const Node* right = frame.node->right.get();
            const Node* left = frame.node->left.get();
            if (right)
                pending.Append(Frame{right, 'R', true, prefix.size()});
            if (left)
                pending.Append(Frame{left, 'L', right == nullptr, prefix.size()});
        }
    }

    NodeLink root_;
    std::size_t size_ = 0;
    Balancing balancing_ = Balancing::kAvl;
    Node* thread_head_ = nullptr;
    TraversalOrder thread_order_ = TraversalOrder::kLNR;
    bool is_threaded_ = false;
};

// ========== Свободные операторы ==========

template <typename T>
BinarySearchTree<T> operator+(const BinarySearchTree<T>& a, const BinarySearchTree<T>& b) {
    BinarySearchTree<T> result(a);
    result += b;
    return result;
}

template <typename T>
BinarySearchTree<T> operator-(const BinarySearchTree<T>& a, const BinarySearchTree<T>& b) {
    BinarySearchTree<T> result(a);
    result -= b;
    return result;
}

template <typename T>
bool operator==(const BinarySearchTree<T>& a, const BinarySearchTree<T>& b) {
    if (a.GetCount() != b.GetCount())
        return false;
    // GetEnumerator создаёт итератор в куче; unique_ptr удалит его сам, даже при исключении
    std::unique_ptr<IEnumerator<T>> first(a.GetEnumerator());
    std::unique_ptr<IEnumerator<T>> second(b.GetEnumerator());
    while (first->MoveNext() && second->MoveNext()) {
        const T& x = first->Current();
        const T& y = second->Current();
        if (x < y || y < x)
            return false;
    }
    return true;
}

template <typename T>
bool operator!=(const BinarySearchTree<T>& a, const BinarySearchTree<T>& b) {
    return !(a == b);
}

template <typename T>
std::ostream& operator<<(std::ostream& out, const BinarySearchTree<T>& tree) {
    out << '{';
    bool first = true;
    tree.Traverse(TraversalOrder::kLNR, [&out, &first](const T& value) {
        out << (first ? "" : ", ") << ToText(value);
        first = false;
    });
    return out << '}';
}

#include "BinarySearchTreeSerialization.tpp"
#include "BinarySearchTreeKeyed.tpp"
