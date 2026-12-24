#pragma once

#include <cstddef>     // std::size_t
#include <limits>      // std::numeric_limits
#include <stdexcept>   // std::invalid_argument
#include <type_traits> // std::is_trivially_destructible_v
#include <utility>     // std::move, std::swap

#include "Exceptions.hpp"
#include "ICollection.hpp"
#include "IEnumerable.hpp"

// ========== DynamicArray<T> - динамический массив (замена std::vector) ==========
// Элементы лежат подряд в одном буфере из кучи. Ёмкость (capacity) растёт вдвое,
// поэтому Append в среднем выполняется за O(1).
//
// Требования к T: конструктор по умолчанию (буфер создаётся через new T[]) и
// присваивание. Можно хранить и некопируемые типы (например, UnqPtr) - тогда
// нельзя копировать сам массив, а добавлять элементы нужно через std::move.
template <class T>
class DynamicArray : public ICollection<T>, public IEnumerable<T> {
public:
    // ---------- Итератор для IEnumerable ----------
    class ArrayEnumerator : public IEnumerator<T> {
    public:
        explicit ArrayEnumerator(const DynamicArray<T>* array) : array_(array) {}

        bool MoveNext() override {
            if (!started_)
                started_ = true;
            else if (index_ < array_->GetCount())
                ++index_;
            return index_ < array_->GetCount();
        }

        const T& Current() const override {
            if (!started_ || index_ >= array_->GetCount())
                throw IndexOutOfRange("ArrayEnumerator: no current element");
            return array_->Get(index_);
        }

        void Reset() override {
            started_ = false;
            index_ = 0;
        }

    private:
        const DynamicArray<T>* array_;
        std::size_t index_ = 0;
        bool started_ = false;
    };

    // ---------- Конструкторы, копирование, перемещение ----------
    DynamicArray() = default;

    // count элементов, равных T() (для чисел - нули)
    explicit DynamicArray(unsigned long count) {
        Allocate(count);
        try {
            for (std::size_t i = 0; i < count; ++i)
                data_[i] = T();
        } catch (...) {
            delete[] data_; // деструктор не вызовется, если бросил конструктор
            throw;
        }
        size_ = count;
    }

    // count копий value
    DynamicArray(unsigned long count, const T& value) {
        Allocate(count);
        try {
            for (std::size_t i = 0; i < count; ++i)
                data_[i] = value;
        } catch (...) {
            delete[] data_; // деструктор не вызовется, если бросил конструктор
            throw;
        }
        size_ = count;
    }

    // Копия count элементов обычного массива items
    DynamicArray(const T* items, unsigned long count) {
        if (items == nullptr && count > 0)
            throw std::invalid_argument("DynamicArray: items is nullptr");
        CopyFrom(items, count);
    }

    DynamicArray(const DynamicArray<T>& other) { CopyFrom(other.data_, other.size_); }

    DynamicArray(DynamicArray<T>&& other) noexcept
        : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    // Copy-and-swap: если копирование бросит исключение, *this не изменится
    DynamicArray<T>& operator=(const DynamicArray<T>& other) {
        if (this != &other) {
            DynamicArray<T> copy(other);
            Swap(copy);
        }
        return *this;
    }

    DynamicArray<T>& operator=(DynamicArray<T>&& other) noexcept {
        if (this != &other) {
            delete[] data_;
            data_ = other.data_;
            size_ = other.size_;
            capacity_ = other.capacity_;
            other.data_ = nullptr;
            other.size_ = 0;
            other.capacity_ = 0;
        }
        return *this;
    }

    ~DynamicArray() override { delete[] data_; }

    // ---------- Информация ----------
    unsigned long GetCount() const override { return size_; }
    unsigned long GetSize() const { return size_; } // то же, что GetCount (название из задания)
    unsigned long GetCapacity() const { return capacity_; }

    // ---------- Доступ (все методы проверяют индекс) ----------
    const T& Get(std::size_t index) const override {
        CheckIndex(index);
        return data_[index];
    }

    T& Get(std::size_t index) {
        CheckIndex(index);
        return data_[index];
    }

    const T& operator[](std::size_t index) const { return Get(index); }
    T& operator[](std::size_t index) { return Get(index); }

    const T& GetFirst() const {
        CheckNotEmpty();
        return data_[0];
    }

    T& GetFirst() {
        CheckNotEmpty();
        return data_[0];
    }

    const T& GetLast() const {
        CheckNotEmpty();
        return data_[size_ - 1];
    }

    T& GetLast() {
        CheckNotEmpty();
        return data_[size_ - 1];
    }

    void Set(std::size_t index, const T& value) {
        CheckIndex(index);
        data_[index] = value;
    }

    void Set(std::size_t index, T&& value) {
        CheckIndex(index);
        data_[index] = std::move(value);
    }

    // ---------- Изменение ----------

    // Добавить в конец, в среднем O(1)
    void Append(const T& value) {
        if (size_ < capacity_) {
            data_[size_] = value;
        } else {
            // value может ссылаться на элемент этого же массива (arr.Append(arr[0])),
            // а старый буфер при росте удаляется - поэтому сначала копируем
            const unsigned long new_size = NextSize();
            T copy(value);
            Grow(new_size);
            data_[size_] = std::move(copy);
        }
        ++size_;
    }

    void Append(T&& value) {
        if (size_ < capacity_) {
            data_[size_] = std::move(value);
        } else {
            const unsigned long new_size = NextSize();
            T moved(std::move(value));
            Grow(new_size);
            data_[size_] = std::move(moved);
        }
        ++size_;
    }

    // Добавить в начало, O(n)
    void Prepend(const T& value) { InsertAt(value, 0); }
    void Prepend(T&& value) { InsertAt(std::move(value), 0); }

    // Вставить так, чтобы новый элемент получил индекс index; index == GetCount() - вставка в конец. O(n)
    void InsertAt(const T& value, std::size_t index) {
        if (index > size_)
            throw IndexOutOfRange("DynamicArray::InsertAt: index out of range");
        T copy(value); // см. комментарий в Append
        InsertAt(std::move(copy), index);
    }

    void InsertAt(T&& value, std::size_t index) {
        if (index > size_)
            throw IndexOutOfRange("DynamicArray::InsertAt: index out of range");
        const unsigned long new_size = NextSize();
        T moved(std::move(value)); // value может быть элементом этого же массива
        if (size_ == capacity_)
            Grow(new_size);
        for (std::size_t i = size_; i > index; --i)
            data_[i] = std::move(data_[i - 1]);
        data_[index] = std::move(moved);
        ++size_;
    }

    // Удалить элемент, остальные сдвигаются влево. O(n)
    void RemoveAt(std::size_t index) {
        CheckIndex(index);
        for (std::size_t i = index; i + 1 < size_; ++i)
            data_[i] = std::move(data_[i + 1]);
        --size_;
        data_[size_] = T(); // освобождаем ресурсы удалённого элемента (важно для UnqPtr, строк и т.п.)
    }

    // Удалить последний элемент, O(1)
    void RemoveLast() {
        CheckNotEmpty();
        --size_;
        data_[size_] = T();
    }

    // Удалить все элементы. Ёмкость сохраняется - повторное заполнение не будет выделять память
    void Clear() { Resize(0); }

    // Изменить количество элементов. Новые элементы равны T(), лишние удаляются
    void Resize(unsigned long new_size) {
        if (new_size > capacity_)
            Grow(new_size);
        if (new_size > size_) {
            for (std::size_t i = size_; i < new_size; ++i)
                data_[i] = T();
        } else if constexpr (!std::is_trivially_destructible_v<T>) {
            // Для int/double это не нужно, а у строк, UnqPtr и т.п. освобождаем ресурсы
            for (std::size_t i = new_size; i < size_; ++i)
                data_[i] = T();
        }
        size_ = new_size;
    }

    // Заранее выделить память под new_capacity элементов (количество элементов не меняется)
    void Reserve(unsigned long new_capacity) {
        if (new_capacity <= capacity_)
            return;
        T* new_data = new T[new_capacity];
        try {
            for (std::size_t i = 0; i < size_; ++i)
                new_data[i] = std::move(data_[i]);
        } catch (...) {
            delete[] new_data;
            throw;
        }
        delete[] data_;
        data_ = new_data;
        capacity_ = new_capacity;
    }

    void Swap(DynamicArray<T>& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(size_, other.size_);
        std::swap(capacity_, other.capacity_);
    }

    // ---------- Обход ----------
    // Обычные указатели - самый быстрый обход:
    //     for (int& x : array) x *= 2;
    T* begin() { return data_; }
    T* end() { return data_ + size_; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + size_; }

    IEnumerator<T>* GetEnumerator() const override { return new ArrayEnumerator(this); }

private:
    void CheckIndex(std::size_t index) const {
        if (index >= size_)
            throw IndexOutOfRange("DynamicArray: index out of range");
    }

    void CheckNotEmpty() const {
        if (size_ == 0)
            throw EmptyCollection("DynamicArray: array is empty");
    }

    // Только для конструкторов: выделить буфер, когда массив ещё пуст
    void Allocate(unsigned long count) {
        if (count > 0) {
            data_ = new T[count];
            capacity_ = count;
        }
    }

    // Только для конструкторов: стать копией count элементов items
    void CopyFrom(const T* items, unsigned long count) {
        Allocate(count);
        try {
            for (std::size_t i = 0; i < count; ++i)
                data_[i] = items[i];
        } catch (...) {
            delete[] data_;
            throw;
        }
        size_ = count;
    }

    unsigned long NextSize() const {
        if (size_ == std::numeric_limits<unsigned long>::max())
            throw std::length_error("DynamicArray: element count limit reached");
        return size_ + 1;
    }

    // Увеличить ёмкость хотя бы до min_capacity: вдвое (или до 4, если массив пуст)
    void Grow(unsigned long min_capacity) {
        constexpr unsigned long limit = std::numeric_limits<unsigned long>::max();
        unsigned long new_capacity = min_capacity;
        if (capacity_ == 0 && min_capacity < 4)
            new_capacity = 4;
        else if (capacity_ <= limit / 2 && capacity_ * 2 > min_capacity)
            new_capacity = capacity_ * 2;
        Reserve(new_capacity);
    }

    T* data_ = nullptr;
    unsigned long size_ = 0;
    unsigned long capacity_ = 0;
};
