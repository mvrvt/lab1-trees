#pragma once

#include <ostream> // std::ostream

#include "tree/BinarySearchTree.hpp"
#include "tree/ValueIo.hpp"

template <typename T>
void PrintStructure(std::ostream& out, const BinarySearchTree<T>& tree);

template <typename T, typename Label>
void PrintStructure(std::ostream& out, const BinarySearchTree<T>& tree, Label label);

template <typename TKey, typename TValue>
void PrintStructure(std::ostream& out, const BinarySearchTree<TKey, TValue>& tree);

template <typename TKey, typename TValue, typename Label>
void PrintStructure(std::ostream& out,
                    const BinarySearchTree<TKey, TValue>& tree,
                    Label label);

template <typename T>
std::ostream& operator<<(std::ostream& out, const BinarySearchTree<T>& tree);

#include "BinarySearchTreePrint.tpp"