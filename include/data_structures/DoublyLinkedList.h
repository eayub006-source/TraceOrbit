#pragma once

// Custom generic doubly linked list (Eshal Ayub's module).
// Node holds prev and next pointers; supports O(1) pushFront/pushBack and
// bidirectional traversal, O(n) find/remove. Deep-copy and move-safe (Rule of Five).

#include <cstddef>
#include <utility>

template <typename T>
class DoublyLinkedList {
private:
    struct Node {
        T data;
        Node* prev;
        Node* next;
        explicit Node(const T& value, Node* p = nullptr, Node* n = nullptr)
            : data(value), prev(p), next(n) {}
        explicit Node(T&& value, Node* p = nullptr, Node* n = nullptr)
            : data(std::move(value)), prev(p), next(n) {}
    };

    Node* head_;
    Node* tail_;
    std::size_t size_;

    void copyFrom(const DoublyLinkedList& other) {
        for (Node* cur = other.head_; cur != nullptr; cur = cur->next) {
            pushBack(cur->data);
        }
    }

    void destroyNodes() noexcept {
        Node* cur = head_;
        while (cur != nullptr) {
            Node* next = cur->next;
            delete cur;
            cur = next;
        }
        head_ = nullptr;
        tail_ = nullptr;
        size_ = 0;
    }

public:
    DoublyLinkedList() noexcept : head_(nullptr), tail_(nullptr), size_(0) {}

    // Strong guarantee: if copying an element throws, every node allocated so
    // far is released before the exception propagates.
    DoublyLinkedList(const DoublyLinkedList& other)
        : head_(nullptr), tail_(nullptr), size_(0) {
        try {
            copyFrom(other);
        } catch (...) {
            destroyNodes();
            throw;
        }
    }

    DoublyLinkedList& operator=(const DoublyLinkedList& other) {
        if (this != &other) {
            DoublyLinkedList copy(other);
            swap(copy);
        }
        return *this;
    }

    DoublyLinkedList(DoublyLinkedList&& other) noexcept
        : head_(other.head_), tail_(other.tail_), size_(other.size_) {
        other.head_ = nullptr;
        other.tail_ = nullptr;
        other.size_ = 0;
    }

    DoublyLinkedList& operator=(DoublyLinkedList&& other) noexcept {
        if (this != &other) {
            destroyNodes();
            head_ = other.head_;
            tail_ = other.tail_;
            size_ = other.size_;
            other.head_ = nullptr;
            other.tail_ = nullptr;
            other.size_ = 0;
        }
        return *this;
    }

    ~DoublyLinkedList() { destroyNodes(); }

    void swap(DoublyLinkedList& other) noexcept {
        Node* h = head_; Node* t = tail_; std::size_t s = size_;
        head_ = other.head_; tail_ = other.tail_; size_ = other.size_;
        other.head_ = h; other.tail_ = t; other.size_ = s;
    }

    void pushFront(const T& value) {
        Node* node = new Node(value, nullptr, head_);
        if (head_ != nullptr) {
            head_->prev = node;
        } else {
            tail_ = node;
        }
        head_ = node;
        ++size_;
    }

    void pushBack(const T& value) {
        Node* node = new Node(value, tail_, nullptr);
        if (tail_ != nullptr) {
            tail_->next = node;
        } else {
            head_ = node;
        }
        tail_ = node;
        ++size_;
    }

    void pushFront(T&& value) {
        Node* node = new Node(std::move(value), nullptr, head_);
        if (head_ != nullptr) {
            head_->prev = node;
        } else {
            tail_ = node;
        }
        head_ = node;
        ++size_;
    }

    void pushBack(T&& value) {
        Node* node = new Node(std::move(value), tail_, nullptr);
        if (tail_ != nullptr) {
            tail_->next = node;
        } else {
            head_ = node;
        }
        tail_ = node;
        ++size_;
    }

    // Removes the first node whose data equals value. Returns true if removed.
    bool remove(const T& value) {
        Node* cur = head_;
        while (cur != nullptr) {
            if (cur->data == value) {
                unlink(cur);
                return true;
            }
            cur = cur->next;
        }
        return false;
    }

    // Inserts value so that it becomes element `index` (0 <= index <= size()).
    // Returns false for out-of-range indices.
    bool insertAt(std::size_t index, const T& value) {
        if (index > size_) return false;
        if (index == 0) { pushFront(value); return true; }
        if (index == size_) { pushBack(value); return true; }
        Node* cur = head_;
        for (std::size_t i = 0; i < index; ++i) cur = cur->next;
        Node* node = new Node(value, cur->prev, cur);
        cur->prev->next = node;
        cur->prev = node;
        ++size_;
        return true;
    }

    bool removeAt(std::size_t index) {
        if (index >= size_) return false;
        Node* cur = head_;
        for (std::size_t i = 0; i < index; ++i) cur = cur->next;
        unlink(cur);
        return true;
    }

    T* find(const T& value) {
        for (Node* cur = head_; cur != nullptr; cur = cur->next) {
            if (cur->data == value) return &cur->data;
        }
        return nullptr;
    }

    const T* find(const T& value) const {
        for (Node* cur = head_; cur != nullptr; cur = cur->next) {
            if (cur->data == value) return &cur->data;
        }
        return nullptr;
    }

    // Apply fn to each element from head to tail / tail to head.
    template <typename Fn>
    void traverseForward(Fn fn) const {
        for (const Node* cur = head_; cur != nullptr; cur = cur->next) fn(cur->data);
    }

    template <typename Fn>
    void traverseBackward(Fn fn) const {
        for (const Node* cur = tail_; cur != nullptr; cur = cur->prev) fn(cur->data);
    }

    template <typename Fn>
    void forEach(Fn fn) {
        for (Node* cur = head_; cur != nullptr; cur = cur->next) fn(cur->data);
    }

    const T* front() const { return head_ != nullptr ? &head_->data : nullptr; }
    T* front() { return head_ != nullptr ? &head_->data : nullptr; }
    const T* back() const { return tail_ != nullptr ? &tail_->data : nullptr; }
    T* back() { return tail_ != nullptr ? &tail_->data : nullptr; }
    const T* at(std::size_t index) const {
        if (index >= size_) return nullptr;
        const Node* cur = head_;
        for (std::size_t i = 0; i < index; ++i) cur = cur->next;
        return &cur->data;
    }

    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    void clear() noexcept { destroyNodes(); }

private:
    void unlink(Node* node) noexcept {
        if (node->prev != nullptr) node->prev->next = node->next;
        else head_ = node->next;
        if (node->next != nullptr) node->next->prev = node->prev;
        else tail_ = node->prev;
        delete node;
        --size_;
    }
};
