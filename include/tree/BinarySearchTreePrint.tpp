#pragma once

namespace bst_print_detail {

inline void PrintNodeLabel(std::ostream& out, const std::string& label) {
    out << (label.empty() ? "\"\"" : label) << '\n';
}

template <typename Node, typename Label>
void PrintBranch(std::ostream& out, const Node* node,
                 char side, bool is_last, Label& label) {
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
        PrintNodeLabel(out, label(frame.node->GetValue()));

        // Вертикальная линия продолжается, если у узла есть следующая ветвь на его уровне.
        prefix += frame.is_last ? "    " : "|   ";
        const Node* right = frame.node->GetRight();
        const Node* left = frame.node->GetLeft();

        if (right)
            pending.Append(Frame{right, 'R', true, prefix.size()});
        if (left)
            pending.Append(Frame{left, 'L', right == nullptr, prefix.size()});
    }
}

template <typename Node, typename Label>
void PrintFromRoot(std::ostream& out, const Node* root, Label& label) {
    if (!root) {
        out << "(empty)\n";
        return;
    }

    PrintNodeLabel(out, label(root->GetValue()));
    const Node* left = root->GetLeft();
    const Node* right = root->GetRight();

    if (left)
        PrintBranch(out, left, 'L', right == nullptr, label);
    if (right)
        PrintBranch(out, right, 'R', true, label);
}

} // namespace bst_print_detail

template <typename T>
void PrintStructure(std::ostream& out, const BinarySearchTree<T>& tree) {
    PrintStructure(out, tree, [](const T& value) { return ToText(value); });
}

template <typename T, typename Label>
void PrintStructure(std::ostream& out, const BinarySearchTree<T>& tree, Label label) {
    bst_print_detail::PrintFromRoot(out, tree.GetRoot(), label);
}

template <typename TKey, typename TValue>
void PrintStructure(std::ostream& out, const BinarySearchTree<TKey, TValue>& tree) {
    PrintStructure(out, tree, [](const TKey& key, const TValue&) { return ToText(key); });
}

template <typename TKey, typename TValue, typename Label>
void PrintStructure(std::ostream& out,
                    const BinarySearchTree<TKey, TValue>& tree,
                    Label label) {
    auto entry_label = [&label](const auto& entry) {
        return label(entry.key, entry.value.value());
    };
    bst_print_detail::PrintFromRoot(out, tree.GetRoot(), entry_label);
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
