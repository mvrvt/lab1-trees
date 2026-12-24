#pragma once

#include <memory>

#include "lab2_files/DynamicArray.hpp"
#include "lab2_files/Exceptions.hpp"
#include "lab2_files/IEnumerator.hpp"

template <typename T, typename Node>
class BSTEnumerator : public IEnumerator<T> {
public:
    explicit BSTEnumerator(const Node* root) : root_(root) {}

    bool MoveNext() override {
        if (!started_) {
            started_ = true;
            PushLeftPath(root_);
        } else if (current_ != nullptr) {
            PushLeftPath(current_->GetRight());
        }
        if (stack_.IsEmpty()) {
            current_ = nullptr;
            return false;
        }
        current_ = stack_.GetLast();
        stack_.RemoveLast();
        return true;
    }

    const T& Current() const override {
        if (current_ == nullptr)
            throw IndexOutOfRange("BSTEnumerator: no current element");
        return current_->GetValue();
    }

    void Reset() override {
        started_ = false;
        current_ = nullptr;
        stack_.Clear();
    }

private:
    void PushLeftPath(const Node* node) {
        while (node != nullptr) {
            stack_.Append(node);
            node = node->GetLeft();
        }
    }

    const Node* root_;
    const Node* current_ = nullptr;
    DynamicArray<const Node*> stack_;
    bool started_ = false;
};

template <typename T, typename Node>
std::unique_ptr<IEnumerator<T>> MakeInOrderEnumerator(const Node* root) {
    return std::make_unique<BSTEnumerator<T, Node>>(root);
}
