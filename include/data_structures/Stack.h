#pragma once

// Custom generic stack (Eshal Ayub's module), used for undo/redo snapshots.
// Dynamic array with amortized O(1) push/pop/peek; no std::stack or std::vector.
// Stores reversible value snapshots or command objects, never pointers to
// records owned by another module.

#include <cstddef>
#include <utility>

template <typename T>
class Stack {
private:
    T* data_;
    std::size_t size_;
    std::size_t capacity_;

    void reserve(std::size_t newCapacity) {
        if (newCapacity <= capacity_) return;
        T* fresh = new T[newCapacity];
        for (std::size_t i = 0; i < size_; ++i) fresh[i] = std::move(data_[i]);
        delete[] data_;
        data_ = fresh;
        capacity_ = newCapacity;
    }

public:
    explicit Stack(std::size_t initialCapacity = 16)
        : data_(nullptr), size_(0), capacity_(0) {
        reserve(initialCapacity > 0 ? initialCapacity : 1);
    }

    Stack(const Stack& other) : data_(nullptr), size_(0), capacity_(0) {
        reserve(other.size_ > 0 ? other.size_ : 1);
        for (std::size_t i = 0; i < other.size_; ++i) data_[i] = other.data_[i];
        size_ = other.size_;
    }

    Stack& operator=(const Stack& other) {
        if (this != &other) {
            Stack copy(other);
            swap(copy);
        }
        return *this;
    }

    Stack(Stack&& other) noexcept
        : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    Stack& operator=(Stack&& other) noexcept {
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

    ~Stack() { delete[] data_; }

    void swap(Stack& other) noexcept {
        T* d = data_; std::size_t s = size_; std::size_t c = capacity_;
        data_ = other.data_; size_ = other.size_; capacity_ = other.capacity_;
        other.data_ = d; other.size_ = s; other.capacity_ = c;
    }

    void push(const T& value) {
        if (size_ == capacity_) reserve(capacity_ > 0 ? capacity_ * 2 : 1);  // also revives a moved-from stack
        data_[size_++] = value;
    }

    void push(T&& value) {
        if (size_ == capacity_) reserve(capacity_ > 0 ? capacity_ * 2 : 1);
        data_[size_++] = std::move(value);
    }

    // Returns false when empty; caller supplies output to avoid default-constructibility requirements.
    bool pop(T& out) {
        if (isEmpty()) return false;
        out = std::move(data_[--size_]);
        return true;
    }

    bool peek(T& out) const {
        if (isEmpty()) return false;
        out = data_[size_ - 1];
        return true;
    }

    bool isEmpty() const noexcept { return size_ == 0; }
    std::size_t size() const noexcept { return size_; }
    // Requires T to be default-constructible and assignable so resources held by
    // popped/cleared snapshots (e.g. strings, cargo lists) are released promptly.
    void clear() {
        for (std::size_t i = 0; i < size_; ++i) data_[i] = T{};
        size_ = 0;
    }

private:
};
