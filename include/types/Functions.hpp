#pragma once

#include <cstddef>
#include <istream>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>

class NamedFunction {
public:
    using Pointer = int (*)(int);
    static constexpr unsigned long kCount = 5;

    NamedFunction() : name_("inc1"), function_(&Inc1) {}

    std::string_view Name() const { return name_; }
    int operator()(int x) const { return function_(x); }

    static const NamedFunction& At(std::size_t index) {
        static const NamedFunction catalog[] = {
            {"inc1", &Inc1},
            {"inc2", &Inc2},
            {"negate", &Negate},
            {"square", &Square},
            {"twice", &Twice},
        };
        static_assert(sizeof(catalog) / sizeof(catalog[0]) == kCount);

        if (index >= kCount)
            throw std::out_of_range("номер функции вне списка");
        return catalog[index];
    }

    static const NamedFunction& ByName(std::string_view name) {
        for (std::size_t i = 0; i < kCount; ++i) {
            const NamedFunction& function = At(i);
            if (function.Name() == name)
                return function;
        }
        throw std::invalid_argument("неизвестная функция: " + std::string(name));
    }

    friend bool operator<(const NamedFunction& a, const NamedFunction& b) {
        return a.name_ < b.name_;
    }

    friend std::ostream& operator<<(std::ostream& out, const NamedFunction& function) {
        return out << function.name_;
    }

    friend std::istream& operator>>(std::istream& in, NamedFunction& function) {
        std::string name;
        if (in >> name) {
            try {
                function = ByName(name);
            } catch (const std::invalid_argument&) {
                in.setstate(std::ios::failbit);
            }
        }
        return in;
    }

private:
    NamedFunction(std::string_view name, Pointer function)
        : name_(name), function_(function) {}

    static int CheckedInt(long long result) {
        if (result < std::numeric_limits<int>::min() ||
            result > std::numeric_limits<int>::max())
            throw std::overflow_error("результат функции не помещается в int");
        return static_cast<int>(result);
    }

    static int Inc1(int x) { return CheckedInt(x + 1LL); }
    static int Inc2(int x) { return CheckedInt(x + 2LL); }
    static int Negate(int x) { return CheckedInt(-1LL * x); }
    static int Square(int x) { return CheckedInt(1LL * x * x); }
    static int Twice(int x) { return CheckedInt(2LL * x); }

    std::string_view name_;
    Pointer function_;
};
