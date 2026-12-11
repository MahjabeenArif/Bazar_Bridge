#ifndef BAZAARBRIDGE_DYNAMIC_ARRAY_H
#define BAZAARBRIDGE_DYNAMIC_ARRAY_H

#include <stdexcept>
#include <utility>

namespace bb {
namespace dsa {

/**
 * Custom dynamic array implementation replacing std::vector.
 * Access: O(1), Amortized PushBack: O(1), Traversal/Search/RemoveAt: O(n).
 */
template <typename T>
class DynamicArray {
private:
    T* data_;
    int size_;
    int capacity_;

    void resize(int newCapacity) {
        T* next = new T[newCapacity];
        for (int i = 0; i < size_; ++i) {
            next[i] = std::move(data_[i]);
        }
        delete[] data_;
        data_ = next;
        capacity_ = newCapacity;
    }

public:
    explicit DynamicArray(int initialCapacity = 8)
        : data_(nullptr), size_(0), capacity_(initialCapacity > 0 ? initialCapacity : 8) {
        data_ = new T[capacity_];
    }

    DynamicArray(const DynamicArray& other)
        : data_(new T[other.capacity_]), size_(other.size_), capacity_(other.capacity_) {
        for (int i = 0; i < size_; ++i) {
            data_[i] = other.data_[i];
        }
    }

    DynamicArray(DynamicArray&& other) noexcept
        : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    DynamicArray& operator=(const DynamicArray& other) {
        if (this == &other) return *this;
        T* next = new T[other.capacity_];
        for (int i = 0; i < other.size_; ++i) {
            next[i] = other.data_[i];
        }
        delete[] data_;
        data_ = next;
        size_ = other.size_;
        capacity_ = other.capacity_;
        return *this;
    }

    DynamicArray& operator=(DynamicArray&& other) noexcept {
        if (this == &other) return *this;
        delete[] data_;
        data_ = other.data_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
        return *this;
    }

    ~DynamicArray() {
        delete[] data_;
    }

    void pushBack(const T& item) {
        if (size_ >= capacity_) {
            resize(capacity_ > 0 ? capacity_ * 2 : 8);
        }
        data_[size_++] = item;
    }

    void pushBack(T&& item) {
        if (size_ >= capacity_) {
            resize(capacity_ > 0 ? capacity_ * 2 : 8);
        }
        data_[size_++] = std::move(item);
    }

    void popBack() {
        if (size_ == 0) throw std::out_of_range("DynamicArray::popBack on empty array");
        --size_;
    }

    void removeAt(int index) {
        if (index < 0 || index >= size_) throw std::out_of_range("DynamicArray::removeAt index out of range");
        for (int i = index; i < size_ - 1; ++i) {
            data_[i] = std::move(data_[i + 1]);
        }
        --size_;
    }

    void insertAt(int index, const T& item) {
        if (index < 0 || index > size_) throw std::out_of_range("DynamicArray::insertAt index out of range");
        if (size_ >= capacity_) {
            resize(capacity_ > 0 ? capacity_ * 2 : 8);
        }
        for (int i = size_; i > index; --i) {
            data_[i] = std::move(data_[i - 1]);
        }
        data_[index] = item;
        ++size_;
    }

    void clear() {
        size_ = 0;
    }

    T& operator[](int index) {
        if (index < 0 || index >= size_) throw std::out_of_range("DynamicArray index out of range");
        return data_[index];
    }

    const T& operator[](int index) const {
        if (index < 0 || index >= size_) throw std::out_of_range("DynamicArray index out of range");
        return data_[index];
    }

    T& back() {
        if (size_ == 0) throw std::out_of_range("DynamicArray::back on empty array");
        return data_[size_ - 1];
    }

    const T& back() const {
        if (size_ == 0) throw std::out_of_range("DynamicArray::back on empty array");
        return data_[size_ - 1];
    }

    int size() const { return size_; }
    int capacity() const { return capacity_; }
    bool empty() const { return size_ == 0; }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_DYNAMIC_ARRAY_H
