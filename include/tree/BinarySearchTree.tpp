#pragma once

// ---------- Связи узла ----------

template <typename T>
typename BinarySearchTree<T, void>::BSTNode* BinarySearchTree<T, void>::NodeLink::get() const {
    const auto* child = std::get_if<std::unique_ptr<BSTNode>>(&pointer_);
    return child ? child->get() : nullptr;
}

template <typename T>
BinarySearchTree<T, void>::NodeLink::operator bool() const { return get() != nullptr; }

template <typename T>
typename BinarySearchTree<T, void>::BSTNode* BinarySearchTree<T, void>::NodeLink::operator->() const { return get(); }

template <typename T>
typename BinarySearchTree<T, void>::NodeLink& BinarySearchTree<T, void>::NodeLink::operator=(std::unique_ptr<BSTNode> child) noexcept {
    pointer_ = std::move(child);
    return *this;
}

template <typename T>
bool BinarySearchTree<T, void>::NodeLink::IsThread() const { return std::holds_alternative<BSTNode*>(pointer_); }

template <typename T>
typename BinarySearchTree<T, void>::BSTNode* BinarySearchTree<T, void>::NodeLink::GetThread() const {
    const auto* thread = std::get_if<BSTNode*>(&pointer_);
    return thread ? *thread : nullptr;
}

template <typename T>
void BinarySearchTree<T, void>::NodeLink::SetThreadIfEmpty(BSTNode* node) noexcept {
    if (!get())
        pointer_ = node;
}

template <typename T>
void BinarySearchTree<T, void>::NodeLink::ClearThread() noexcept {
    if (IsThread())
        pointer_ = std::unique_ptr<BSTNode>();
}

// ---------- Узел ----------

template <typename T>
BinarySearchTree<T, void>::BSTNode::BSTNode(const T& new_value) : value(new_value) {}

template <typename T>
const T& BinarySearchTree<T, void>::BSTNode::GetValue() const { return value; }

template <typename T>
const typename BinarySearchTree<T, void>::BSTNode* BinarySearchTree<T, void>::BSTNode::GetLeft() const { return left.get(); }

template <typename T>
const typename BinarySearchTree<T, void>::BSTNode* BinarySearchTree<T, void>::BSTNode::GetRight() const { return right.get(); }

template <typename T>
bool BinarySearchTree<T, void>::BSTNode::IsLeftThread() const { return left.IsThread(); }

template <typename T>
bool BinarySearchTree<T, void>::BSTNode::IsRightThread() const { return right.IsThread(); }

template <typename T>
const typename BinarySearchTree<T, void>::BSTNode* BinarySearchTree<T, void>::BSTNode::GetLeftThread() const { return left.GetThread(); }

template <typename T>
const typename BinarySearchTree<T, void>::BSTNode* BinarySearchTree<T, void>::BSTNode::GetRightThread() const { return right.GetThread(); }

// ---------- Создание и присваивание ----------

template <typename T>
BinarySearchTree<T, void>::BinarySearchTree(
    Balancing balancing, EnumeratorFactory factory)
    : balancing_(balancing) {
    if (factory)
        enumerator_factory_ = std::move(factory);
}

template <typename T>
BinarySearchTree<T, void>::BinarySearchTree(const BinarySearchTree<T>& other)
    : BinarySearchTree(other.balancing_, other.enumerator_factory_) {
    CopyNodes(other.root_.get(), root_);
    size_ = other.size_;
    if (other.thread_order_)
        Thread(*other.thread_order_);
}

template <typename T>
BinarySearchTree<T, void>::BinarySearchTree(BinarySearchTree<T>&& other) noexcept
    : root_(std::move(other.root_)), size_(other.size_), balancing_(other.balancing_),
      thread_order_(other.thread_order_) {
    enumerator_factory_.swap(other.enumerator_factory_);
    other.size_ = 0;
    other.thread_order_.reset();
}

template <typename T>
BinarySearchTree<T>& BinarySearchTree<T, void>::operator=(const BinarySearchTree<T>& other) {
    if (this != &other) {
        BinarySearchTree<T> copy(other);
        Swap(copy);
    }
    return *this;
}

template <typename T>
BinarySearchTree<T>& BinarySearchTree<T, void>::operator=(BinarySearchTree<T>&& other) noexcept {
    if (this != &other) {
        Clear();
        Swap(other);
    }
    return *this;
}

template <typename T>
BinarySearchTree<T, void>::~BinarySearchTree() { Clear(); }

// ---------- Информация (IsEmpty берётся из ICollection) ----------

template <typename T>
unsigned long BinarySearchTree<T, void>::GetCount() const { return size_; }

template <typename T>
Balancing BinarySearchTree<T, void>::GetBalancing() const { return balancing_; }

template <typename T>
unsigned long BinarySearchTree<T, void>::GetHeight() const { return static_cast<unsigned long>(Height(root_.get())); }

template <typename T>
const typename BinarySearchTree<T, void>::BSTNode* BinarySearchTree<T, void>::GetRoot() const { return root_.get(); }

// ---------- Поиск ----------

template <typename T>
bool BinarySearchTree<T, void>::Contains(const T& value) const { return FindNode(value) != nullptr; }

template <typename T>
const T& BinarySearchTree<T, void>::Find(const T& value) const {
    const Node* node = FindNode(value);
    if (node == nullptr)
        throw ElementNotFound("BinarySearchTree::Find: element not found");
    return node->value;
}

// ---------- Доступ по индексу (ICollection) ----------

template <typename T>
const T& BinarySearchTree<T, void>::Get(std::size_t index) const {
    if (index >= size_)
        throw IndexOutOfRange("BinarySearchTree::Get: index out of range");
    const Node* node = root_.get();
    while (true) {
        unsigned long left_size = Size(node->left.get());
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

template <typename T>
std::size_t BinarySearchTree<T, void>::IndexOf(const T& value) const {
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

template <typename T>
template <typename Func>
void BinarySearchTree<T, void>::Traverse(TraversalOrder order, Func visit) const {
    const Node* root = root_.get();
    TraverseNodes(root, GetTraversalSteps(order), [&visit](const Node* node) { visit(node->value); });
}

template <typename T>
DynamicArray<T> BinarySearchTree<T, void>::ToArray(TraversalOrder order) const {
    DynamicArray<T> result;
    result.Reserve(size_);
    Traverse(order, [&result](const T& value) { result.Append(value); });
    return result;
}

template <typename T>
IEnumerator<T>* BinarySearchTree<T, void>::GetEnumerator() const {
    auto enumerator = enumerator_factory_(root_.get());
    if (!enumerator)
        throw std::logic_error("BinarySearchTree: enumerator factory returned nullptr");
    return enumerator.release();
}

// ---------- Прошивка ----------

template <typename T>
void BinarySearchTree<T, void>::Thread(TraversalOrder order) {
    const TraversalSteps steps = GetTraversalSteps(order);
    const bool right_first = IsRightFirst(order);
    Node* previous = nullptr;

    TraverseNodes(root_.get(), steps, [&](Node* node) {
        LinkForSide(node, right_first).SetThreadIfEmpty(previous);
        if (previous)
            LinkForSide(previous, !right_first).SetThreadIfEmpty(node);
        previous = node;
    });

    if (previous)
        LinkForSide(previous, !right_first).SetThreadIfEmpty(nullptr);
    thread_order_ = order;
}

template <typename T>
bool BinarySearchTree<T, void>::IsThreaded() const { return thread_order_.has_value(); }

template <typename T>
TraversalOrder BinarySearchTree<T, void>::GetThreadOrder() const {
    if (!IsThreaded())
        throw TreeNotThreaded("BinarySearchTree: tree is not threaded (call Thread first)");
    return *thread_order_;
}

template <typename T>
template <typename Func>
void BinarySearchTree<T, void>::TraverseThreaded(Func visit) const {
    const TraversalOrder order = GetThreadOrder();
    for (const Node* node = FirstInSubtree(root_.get(), order); node; node = NextThreaded(node, order))
        visit(node->value);
}

// ---------- Map, Where, Reduce ----------

template <typename T>
template <typename U, typename Func>
    requires requires (Func& func, const T& value) {
        { func(value) } -> std::convertible_to<U>;
    }
BinarySearchTree<U> BinarySearchTree<T, void>::Map(
    Func func,
    typename BinarySearchTree<U>::EnumeratorFactory factory) const {
    if constexpr (std::is_same_v<U, T>) {
        if (!factory)
            factory = enumerator_factory_;
    }

    BinarySearchTree<U> result(balancing_, std::move(factory));
    Traverse(TraversalOrder::kNLR, [&result, &func](const T& value) { result.Insert(func(value)); });
    return result;
}

template <typename T>
template <typename Func>
    requires requires (Func& predicate, const T& value) {
        { predicate(value) } -> std::same_as<bool>;
    }
BinarySearchTree<T> BinarySearchTree<T, void>::Where(Func predicate) const {
    BinarySearchTree<T> result(balancing_, enumerator_factory_);
    Traverse(TraversalOrder::kNLR, [&result, &predicate](const T& value) {
        if (predicate(value))
            result.Insert(value);
    });
    return result;
}

template <typename T>
template <typename T2, typename Func>
    requires requires (Func& func, const T& value, T2& accumulator) {
        { func(value, accumulator) } -> std::convertible_to<T2>;
        accumulator = func(value, accumulator);
    }
T2 BinarySearchTree<T, void>::Reduce(Func func, T2 initial, TraversalOrder order) const {
    T2 accumulator = std::move(initial);
    Traverse(order, [&accumulator, &func](const T& value) { accumulator = func(value, accumulator); });
    return accumulator;
}

// ---------- Поддеревья ----------

template <typename T>
BinarySearchTree<T> BinarySearchTree<T, void>::ExtractSubtree(const T& value) const {
    const Node* node = FindNode(value);
    if (node == nullptr)
        throw ElementNotFound("BinarySearchTree::ExtractSubtree: element not found");
    BinarySearchTree<T> result(balancing_, enumerator_factory_);
    CopyNodes(node, result.root_);
    result.size_ = node->size;
    return result;
}

template <typename T>
bool BinarySearchTree<T, void>::ContainsSubtree(const BinarySearchTree<T>& pattern) const {
    if (!pattern.root_)
        return true;
    const Node* candidate = FindNode(pattern.root_->value);
    if (candidate == nullptr || candidate->size != pattern.size_)
        return false; // размеры в узлах есть - разное число узлов видно сразу
    return SameSubtrees(candidate, pattern.root_.get());
}

// ---------- Слияние ----------

template <typename T>
unsigned long BinarySearchTree<T, void>::Merge(const BinarySearchTree<T>& other) {
    if (&other == this)
        return 0;
    unsigned long added = 0;
    other.Traverse(TraversalOrder::kNLR, [this, &added](const T& value) {
        if (Insert(value))
            ++added;
    });
    return added;
}

// ---------- Операторы ----------

template <typename T>
const T& BinarySearchTree<T, void>::operator[](std::size_t index) const {
    return Get(index);
}

template <typename T>
BinarySearchTree<T>& BinarySearchTree<T, void>::operator+=(const T& value) {
    Insert(value);
    return *this;
}

template <typename T>
BinarySearchTree<T>& BinarySearchTree<T, void>::operator-=(const T& value) {
    Remove(value);
    return *this;
}

template <typename T>
BinarySearchTree<T>& BinarySearchTree<T, void>::operator+=(const BinarySearchTree<T>& other) {
    Merge(other);
    return *this;
}

template <typename T>
BinarySearchTree<T>& BinarySearchTree<T, void>::operator-=(const BinarySearchTree<T>& other) {
    if (&other == this) {
        Clear();
    } else {
        other.Traverse(TraversalOrder::kNLR, [this](const T& value) { Remove(value); });
    }
    return *this;
}

template <typename T>
BinarySearchTree<T> BinarySearchTree<T, void>::operator+(const T& value) const {
    BinarySearchTree<T> result(*this);
    result += value;
    return result;
}

template <typename T>
BinarySearchTree<T> BinarySearchTree<T, void>::operator-(const T& value) const {
    BinarySearchTree<T> result(*this);
    result -= value;
    return result;
}

// ---------- Изменение ----------

template <typename T>
bool BinarySearchTree<T, void>::Insert(const T& value) {
    RequireFiniteValue(value);
    const bool inserted = InsertInto(root_, value);
    if (inserted)
        ++size_;
    return inserted;
}

template <typename T>
bool BinarySearchTree<T, void>::Remove(const T& value) {
    RequireFiniteValue(value);
    const bool removed = RemoveFrom(root_, value);
    if (removed)
        --size_;
    return removed;
}

template <typename T>
void BinarySearchTree<T, void>::Clear() noexcept {
    thread_order_.reset();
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

template <typename T>
void BinarySearchTree<T, void>::Swap(BinarySearchTree<T>& other) noexcept {
    std::swap(root_, other.root_);
    std::swap(size_, other.size_);
    std::swap(balancing_, other.balancing_);
    std::swap(thread_order_, other.thread_order_);
    enumerator_factory_.swap(other.enumerator_factory_);
}

// ---------- Печать структуры ----------

template <typename T>
void BinarySearchTree<T, void>::PrintStructure(std::ostream& out) const {
    PrintStructure(out, [](const T& value) { return ToText(value); });
}

template <typename T>
template <typename Label>
void BinarySearchTree<T, void>::PrintStructure(std::ostream& out, Label label) const {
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

template <typename T>
bool BinarySearchTree<T, void>::IsValid() const {
    DynamicArray<const Node*> pending;
    const Node* node = root_.get();
    const Node* previous = nullptr;
    unsigned long count = 0;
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

// ---------- Вспомогательные методы дерева ----------

template <typename T>
void BinarySearchTree<T, void>::Unthread() {
    if (!IsThreaded())
        return;
    TraverseNodes(root_.get(), GetTraversalSteps(TraversalOrder::kNLR), [](Node* node) {
        node->left.ClearThread();
        node->right.ClearThread();
    });
    thread_order_.reset();
}

template <typename T>
bool BinarySearchTree<T, void>::IsRightFirst(TraversalOrder order) {
    return order == TraversalOrder::kNRL ||
           order == TraversalOrder::kRNL ||
           order == TraversalOrder::kRLN;
}

template <typename T>
template <typename NodePtr>
auto& BinarySearchTree<T, void>::LinkForSide(NodePtr node, bool right) {
    return right ? node->right : node->left;
}

template <typename T>
const typename BinarySearchTree<T, void>::Node* BinarySearchTree<T, void>::FirstInSubtree(const Node* node, TraversalOrder order) {
    if (order == TraversalOrder::kNLR || order == TraversalOrder::kNRL)
        return node;

    const bool right_first = IsRightFirst(order);
    const bool postorder = order == TraversalOrder::kLRN || order == TraversalOrder::kRLN;
    while (node) {
        const Node* child = LinkForSide(node, right_first).get();
        if (!child && postorder)
            child = LinkForSide(node, !right_first).get();
        if (!child)
            break;
        node = child;
    }
    return node;
}

template <typename T>
const typename BinarySearchTree<T, void>::Node* BinarySearchTree<T, void>::FindParent(const Node* node) const {
    const Node* parent = nullptr;
    const Node* current = root_.get();
    while (current != node) {
        parent = current;
        current = node->value < current->value ? current->left.get() : current->right.get();
    }
    return parent;
}

template <typename T>
const typename BinarySearchTree<T, void>::Node* BinarySearchTree<T, void>::NextThreaded(const Node* node, TraversalOrder order) const {
    const bool right_first = IsRightFirst(order);
    const auto& first = LinkForSide(node, right_first);
    const auto& second = LinkForSide(node, !right_first);

    // Прямой обход: сначала первый потомок, затем второй потомок или прошивка.
    if (order == TraversalOrder::kNLR || order == TraversalOrder::kNRL) {
        if (first)
            return first.get();
        return second ? second.get() : second.GetThread();
    }

    if (second.IsThread())
        return second.GetThread();

    // Симметричный обход: первый узел второго поддерева.
    if (order == TraversalOrder::kLNR || order == TraversalOrder::kRNL)
        return FirstInSubtree(second.get(), order);

    // Обратный обход: родитель или первый лист его ещё не посещённого поддерева.
    const Node* parent = FindParent(node);
    if (!parent)
        return nullptr;
    const auto& sibling = LinkForSide(parent, !right_first);
    if (!sibling || sibling.get() == node)
        return parent;

    return FirstInSubtree(sibling.get(), order);
}

template <typename T>
bool BinarySearchTree<T, void>::Equivalent(const T& a, const T& b) { return !(a < b) && !(b < a); }

template <typename T>
bool BinarySearchTree<T, void>::SameSubtrees(const Node* first, const Node* second) {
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

template <typename T>
const typename BinarySearchTree<T, void>::Node* BinarySearchTree<T, void>::FindNode(const T& value) const {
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

template <typename T>
template <typename NodePtr, typename Func>
void BinarySearchTree<T, void>::TraverseNodes(NodePtr root, const TraversalSteps& steps, Func visit) {
    struct Frame {
        NodePtr node = nullptr;
        int done_steps = 0;
    };

    DynamicArray<Frame> stack;
    if (root != nullptr) {
        // Весь стек выделяется до первого visit (в том числе при Thread/Unthread).
        stack.Reserve(static_cast<unsigned long>(root->height));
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

// ---------- Путь к узлу ----------

template <typename T>
void BinarySearchTree<T, void>::AncestorPath::Push(Link link) {
    if (count_ < kInlineCount)
        links_[count_] = link;
    else
        overflow_.Append(link);
    ++count_;
}

template <typename T>
typename BinarySearchTree<T, void>::Link BinarySearchTree<T, void>::AncestorPath::Pop() {
    --count_;
    if (count_ < kInlineCount)
        return links_[count_];
    Link link = overflow_.GetLast();
    overflow_.RemoveLast();
    return link;
}

template <typename T>
bool BinarySearchTree<T, void>::AncestorPath::IsEmpty() const { return count_ == 0; }

template <typename T>
typename BinarySearchTree<T, void>::Link BinarySearchTree<T, void>::LocateLink(NodeLink& root, const T& value, AncestorPath& path) {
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

template <typename T>
void BinarySearchTree<T, void>::RepairPath(AncestorPath& path) {
    while (!path.IsEmpty())
        Rebalance(*path.Pop());
}

template <typename T>
bool BinarySearchTree<T, void>::InsertInto(NodeLink& root, const T& value) {
    AncestorPath path;
    Link link = LocateLink(root, value, path);
    if (*link)
        return false;
    if (size_ == std::numeric_limits<unsigned long>::max())
        throw std::length_error("BinarySearchTree: element count limit reached");
    auto child = std::make_unique<Node>(value);
    Unthread();
    *link = std::move(child);
    RepairPath(path);
    return true;
}

template <typename T>
bool BinarySearchTree<T, void>::RemoveFrom(NodeLink& root, const T& value) {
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

template <typename T>
typename BinarySearchTree<T, void>::NodeLink BinarySearchTree<T, void>::DetachMin(NodeLink& root) {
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

template <typename T>
int BinarySearchTree<T, void>::Height(const Node* node) { return node ? node->height : 0; }

template <typename T>
unsigned long BinarySearchTree<T, void>::Size(const Node* node) { return node ? node->size : 0; }

template <typename T>
void BinarySearchTree<T, void>::UpdateNode(Node* node) {
    int left_height = Height(node->left.get());
    int right_height = Height(node->right.get());
    node->height = 1 + (left_height > right_height ? left_height : right_height);
    node->size = 1 + Size(node->left.get()) + Size(node->right.get());
}

template <typename T>
int BinarySearchTree<T, void>::BalanceFactor(const Node* node) {
    return Height(node->left.get()) - Height(node->right.get());
}

template <typename T>
void BinarySearchTree<T, void>::RotateRight(NodeLink& node) {
    NodeLink new_root = std::move(node->left);
    node->left = std::move(new_root->right);
    UpdateNode(node.get());
    new_root->right = std::move(node);
    UpdateNode(new_root.get());
    node = std::move(new_root);
}

template <typename T>
void BinarySearchTree<T, void>::RotateLeft(NodeLink& node) {
    NodeLink new_root = std::move(node->right);
    node->right = std::move(new_root->left);
    UpdateNode(node.get());
    new_root->left = std::move(node);
    UpdateNode(new_root.get());
    node = std::move(new_root);
}

template <typename T>
void BinarySearchTree<T, void>::Rebalance(NodeLink& node) {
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

template <typename T>
void BinarySearchTree<T, void>::CopyNodes(const Node* source, NodeLink& destination) {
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

template <typename T>
void BinarySearchTree<T, void>::PrintNodeLabel(std::ostream& out, const std::string& label) {
    out << (label.empty() ? "\"\"" : label) << '\n';
}

template <typename T>
template <typename Label>
void BinarySearchTree<T, void>::PrintBranch(std::ostream& out, const Node* node, char side, bool is_last, Label& label) {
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
    // Сравниваем ключи в симметричном порядке, независимо от фабрик деревьев.
    using Node = typename BinarySearchTree<T>::BSTNode;
    auto first = MakeInOrderEnumerator<T, Node>(a.GetRoot());
    auto second = MakeInOrderEnumerator<T, Node>(b.GetRoot());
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
