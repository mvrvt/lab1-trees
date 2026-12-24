#pragma once

#include <cstddef>
#include <exception>
#include <functional>
#include <iostream>
#include <string>

#include "tree/BinarySearchTreePrint.hpp"
#include "types/Functions.hpp"
#include "ui/Input.hpp"

namespace ui {

inline void RunFunctionDictionaryMenu(Balancing balancing) {
    using Function = std::function<int(int)>;
    BinarySearchTree<int, Function> tree(balancing);

    while (true) {
        std::cout << "\nСловарь функций, записей: " << tree.GetCount() << "\n"
                     "  1. Добавить функцию под ключом\n"
                     "  2. Вызвать функцию по ключу\n"
                     "  3. Удалить функцию по ключу\n"
                     "  4. Показать ключи и дерево\n"
                     "  0. Назад\n";

        try {
            switch (AskChoice(4)) {
            case 0:
                return;
            case 1: {
                const int key = AskParsed<int>("Ключ (int): ", ParseValue<int>);
                for (std::size_t i = 0; i < NamedFunction::kCount; ++i)
                    std::cout << "  " << i + 1 << ". " << NamedFunction::At(i).Name() << "\n";
                const auto number = AskInteger("Номер функции: ", 1,
                                               static_cast<long long>(NamedFunction::kCount));
                const Function function = NamedFunction::At(static_cast<std::size_t>(number - 1));
                tree.Add(key, function);
                std::cout << "Функция добавлена.\n";
                break;
            }
            case 2: {
                const int key = AskParsed<int>("Ключ (int): ", ParseValue<int>);
                const Function& function = tree.Get(key);
                const int x = AskParsed<int>("Аргумент x: ", ParseValue<int>);
                const int result = function(x);
                std::cout << "f(" << x << ") = " << result << "\n";
                break;
            }
            case 3:
                tree.Remove(AskParsed<int>("Ключ (int): ", ParseValue<int>));
                std::cout << "Функция удалена.\n";
                break;
            case 4:
                std::cout << "Ключи:";
                tree.ForEach([](int key, const Function&) { std::cout << " " << key; });
                std::cout << "\n";
                break;
            }
        } catch (const ElementNotFound&) {
            std::cout << "Ошибка: ключ не найден.\n";
        } catch (const std::exception& error) {
            std::cout << "Ошибка: " << error.what() << "\n";
        }
        std::cout << "Дерево " << (balancing == Balancing::kAvl ? "AVL" : "BST") << "\n";
        PrintStructure(std::cout, tree, [](int key, const Function& function) {
            std::string label = std::to_string(key);
            if (const auto* named = function.target<NamedFunction>()) {
                label += " = ";
                label += named->Name();
            }
            return label;
        });
    }
}

} // namespace ui
