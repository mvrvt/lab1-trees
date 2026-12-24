#pragma once

// Сохранить дерево в строку по формату (см. TreeFormat.hpp), например:
//   дерево 5 / 3 8, формат "{К}(Л)[П]"  ->  "{5}({3}()[])[{8}()[]]"
//   то же дерево, формат "(Л){К}[П]"    ->  "((){3}[]){5}[(){8}[]]"
// Закрывающая скобка К и '\' внутри значений экранируются через '\'.
// Бросает TreeFormatError, если формат неверный. O(n), без рекурсии.
template <typename T>
std::string BinarySearchTree<T, void>::ToFormattedString(const std::string& format) const {
    const TreeFormat parsed = ParseTreeFormat(format);
    std::string result;

    // Как в TraverseNodes: для узла помним, сколько групп формата уже выведено
    struct Frame {
        const Node* node;
        std::size_t done_parts;
    };
    DynamicArray<Frame> stack;
    if (root_)
        stack.Append(Frame{root_.get(), 0});
    while (!stack.IsEmpty()) {
        Frame& top = stack.GetLast();
        if (top.done_parts == 3) {
            stack.RemoveLast();
            // Узел выведен целиком - значит, закончилось поддерево родителя:
            // закрываем ту группу родителя, внутри которой мы были
            if (!stack.IsEmpty())
                result += parsed.parts[stack.GetLast().done_parts - 1].close;
            continue;
        }
        const Node* node = top.node; // копируем до Append (см. TraverseNodes)
        const FormatPart part = parsed.parts[top.done_parts];
        ++top.done_parts;

        result += part.open;
        if (part.step == TraversalStep::kNode) {
            result += EscapeText(ToText(node->value), part.close);
            result += part.close;
            continue;
        }
        const Node* child = (part.step == TraversalStep::kLeft) ? node->left.get() : node->right.get();
        if (child != nullptr) {
            if (NeedsChildMarker(parsed, part))
                result += '\\';
            stack.Append(Frame{child, 0});
        } else {
            result += part.close;
        }
    }
    return result;
}

// Читает в формате "{К}(Л)[П]".
template <typename T>
BinarySearchTree<T> BinarySearchTree<T, void>::FromString(
    const std::string& text, Balancing balancing, EnumeratorFactory factory) {
    return FromString(text, kDefaultTreeFormat, balancing, std::move(factory));
}

template <typename T>
BinarySearchTree<T> BinarySearchTree<T, void>::FromString(
    const std::string& text, const std::string& format, Balancing balancing, EnumeratorFactory factory) {
    const TreeFormat parsed_format = ParseTreeFormat(format);
    const auto nodes = FormattedTreeParser<T>(text, parsed_format).Parse();
    BinarySearchTree<T> tree(balancing, std::move(factory));
    if (nodes.IsEmpty())
        return tree;

    if (balancing == Balancing::kAvl) {
        // Воспроизводим прямой обход КЛП независимо от порядка групп формата.
        DynamicArray<std::size_t> pending;
        pending.Append(0);
        while (!pending.IsEmpty()) {
            const auto& node = nodes[pending.GetLast()];
            pending.RemoveLast();
            tree.Insert(node.value);
            if (node.right != kNoParsedNode)
                pending.Append(node.right);
            if (node.left != kNoParsedNode)
                pending.Append(node.left);
        }
        return tree;
    }

    // Сначала выделяем память для всех узлов. Затем соединяем их снизу
    // вверх и вычисляем высоту и размер. Это сохраняет форму за O(n).
    DynamicArray<std::unique_ptr<Node>> owned;
    owned.Reserve(nodes.GetCount());
    for (const auto& node : nodes)
        owned.Append(std::make_unique<Node>(node.value));

    for (std::size_t i = nodes.GetCount(); i > 0; --i) {
        const auto& parsed = nodes[i - 1];
        auto& node = owned[i - 1];
        if (parsed.left != kNoParsedNode)
            node->left = std::move(owned[parsed.left]);
        if (parsed.right != kNoParsedNode)
            node->right = std::move(owned[parsed.right]);
        UpdateNode(node.get());
    }
    tree.root_ = std::move(owned[0]);
    tree.size_ = nodes.GetCount();
    return tree;
}
