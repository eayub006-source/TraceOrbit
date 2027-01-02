#pragma once

// Custom binary max-heap for Eshal's trade recommendations (guide §2/§3).
//
// Ownership note: architecture decision D3 assigns the shared generic
// `MaxHeap.h` to Momna. To avoid silently redefining that shared header, Eshal
// keeps this priority heap local to the trade optimizer. It can be replaced by
// the shared `MaxHeap<T>` once D3 is ratified.
//
// Ordering is supplied by the `Precedes` functor: precedes(a, b) == true means
// `a` must be extracted before `b`.
//
// Complexity: insert O(log n), extractMax O(log n), peekMax O(1),
// buildHeap O(n) (Floyd heapify).

#include <cstddef>
#include <utility>

template <typename T, typename Precedes>
class ProfitMaxHeap {
private:
    T* heap_;
    std::size_t size_;
    std::size_t capacity_;
    Precedes precedes_;

    void grow(std::size_t newCapacity) {
        T* fresh = new T[newCapacity];
        for (std::size_t i = 0; i < size_; ++i) fresh[i] = std::move(heap_[i]);
        delete[] heap_;
        heap_ = fresh;
        capacity_ = newCapacity;
    }

    void heapifyUp(std::size_t index) {
        while (index > 0) {
            std::size_t parent = (index - 1) / 2;
            if (!precedes_(heap_[index], heap_[parent])) break;
            std::swap(heap_[index], heap_[parent]);
            index = parent;
        }
    }

    void heapifyDown(std::size_t index) {
        while (true) {
            std::size_t left = 2 * index + 1;
            std::size_t right = left + 1;
            std::size_t best = index;
            if (left < size_ && precedes_(heap_[left], heap_[best])) best = left;
            if (right < size_ && precedes_(heap_[right], heap_[best])) best = right;
            if (best == index) break;
            std::swap(heap_[index], heap_[best]);
            index = best;
        }
    }

public:
    explicit ProfitMaxHeap(std::size_t initialCapacity = 8)
        : heap_(nullptr), size_(0), capacity_(0) {
        capacity_ = initialCapacity > 0 ? initialCapacity : 1;
        heap_ = new T[capacity_];
    }

    ~ProfitMaxHeap() { delete[] heap_; }

    ProfitMaxHeap(const ProfitMaxHeap&) = delete;
    ProfitMaxHeap& operator=(const ProfitMaxHeap&) = delete;

    void insert(const T& value) {
        if (size_ == capacity_) grow(capacity_ * 2);
        heap_[size_] = value;
        heapifyUp(size_);
        ++size_;
    }

    // Removes and returns the highest-priority element. Returns false when empty.
    bool extractMax(T& out) {
        if (size_ == 0) return false;
        out = std::move(heap_[0]);
        --size_;
        if (size_ > 0) {
            heap_[0] = std::move(heap_[size_]);
            heapifyDown(0);
        }
        return true;
    }

    bool peekMax(T& out) const {
        if (size_ == 0) return false;
        out = heap_[0];
        return true;
    }

    // Replaces the heap contents with `count` values and restores the heap
    // property in O(n) using bottom-up heapify.
    void buildHeap(const T* values, std::size_t count) {
        if (count > capacity_) grow(count);
        for (std::size_t i = 0; i < count; ++i) heap_[i] = values[i];
        size_ = count;
        if (size_ < 2) return;
        for (std::size_t i = size_ / 2; i-- > 0;) heapifyDown(i);
    }

    bool isEmpty() const noexcept { return size_ == 0; }
    std::size_t size() const noexcept { return size_; }
    void clear() noexcept { size_ = 0; }
};
