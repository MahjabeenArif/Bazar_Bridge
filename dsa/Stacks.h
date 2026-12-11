#ifndef BAZAARBRIDGE_STACKS_H
#define BAZAARBRIDGE_STACKS_H

#include <stdexcept>

namespace bb {
namespace dsa {

/**
 * Stack implemented using a custom resizable array.
 * Push/Pop/Peek: O(1) amortized.
 */
template <typename T>
class ArrayStack {
private:
    T* data_;
    int top_;
    int capacity_;

    void resize(int newCap) {
        T* next = new T[newCap];
        for (int i = 0; i <= top_; ++i) {
            next[i] = data_[i];
        }
        delete[] data_;
        data_ = next;
        capacity_ = newCap;
    }

public:
    explicit ArrayStack(int cap = 16)
        : data_(new T[cap > 0 ? cap : 16]), top_(-1), capacity_(cap > 0 ? cap : 16) {}

    ArrayStack(const ArrayStack& other)
        : data_(new T[other.capacity_]), top_(other.top_), capacity_(other.capacity_) {
        for (int i = 0; i <= top_; ++i) data_[i] = other.data_[i];
    }

    ArrayStack& operator=(const ArrayStack& other) {
        if (this == &other) return *this;
        T* next = new T[other.capacity_];
        for (int i = 0; i <= other.top_; ++i) next[i] = other.data_[i];
        delete[] data_;
        data_ = next;
        top_ = other.top_;
        capacity_ = other.capacity_;
        return *this;
    }

    ~ArrayStack() { delete[] data_; }

    void push(const T& item) {
        if (top_ + 1 >= capacity_) resize(capacity_ * 2);
        data_[++top_] = item;
    }

    T pop() {
        if (empty()) throw std::out_of_range("ArrayStack::pop on empty stack");
        return data_[top_--];
    }

    const T& peek() const {
        if (empty()) throw std::out_of_range("ArrayStack::peek on empty stack");
        return data_[top_];
    }

    void clear() { top_ = -1; }
    int size() const { return top_ + 1; }
    bool empty() const { return top_ < 0; }
};

template <typename T>
struct StackNode {
    T data;
    StackNode* next;
    StackNode(const T& val, StackNode* nxt) : data(val), next(nxt) {}
};

/**
 * Stack implemented using a custom singly-linked node chain.
 * Push/Pop/Peek: O(1) worst-case.
 */
template <typename T>
class LinkedStack {
private:
    StackNode<T>* top_;
    int size_;

    void copyFrom(const LinkedStack& other) {
        if (!other.top_) return;
        ArrayStack<T> temp(other.size_);
        StackNode<T>* curr = other.top_;
        while (curr) {
            temp.push(curr->data);
            curr = curr->next;
        }
        while (!temp.empty()) {
            push(temp.pop());
        }
    }

public:
    LinkedStack() : top_(nullptr), size_(0) {}

    LinkedStack(const LinkedStack& other) : top_(nullptr), size_(0) {
        copyFrom(other);
    }

    LinkedStack& operator=(const LinkedStack& other) {
        if (this == &other) return *this;
        clear();
        copyFrom(other);
        return *this;
    }

    ~LinkedStack() { clear(); }

    void push(const T& item) {
        top_ = new StackNode<T>(item, top_);
        ++size_;
    }

    T pop() {
        if (!top_) throw std::out_of_range("LinkedStack::pop on empty stack");
        StackNode<T>* node = top_;
        T val = node->data;
        top_ = top_->next;
        delete node;
        --size_;
        return val;
    }

    const T& peek() const {
        if (!top_) throw std::out_of_range("LinkedStack::peek on empty stack");
        return top_->data;
    }

    void clear() {
        while (top_) {
            StackNode<T>* nxt = top_->next;
            delete top_;
            top_ = nxt;
        }
        size_ = 0;
    }

    template <typename Visitor>
    void traverseTopDown(Visitor fn) const {
        StackNode<T>* curr = top_;
        while (curr) {
            fn(curr->data);
            curr = curr->next;
        }
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_STACKS_H
