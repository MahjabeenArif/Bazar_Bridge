#ifndef BAZAARBRIDGE_QUEUES_H
#define BAZAARBRIDGE_QUEUES_H

#include <stdexcept>

namespace bb {
namespace dsa {

/**
 * Queue implemented with a circular array buffer.
 * Enqueue/Dequeue/Front: O(1) amortized.
 */
template <typename T>
class CircularArrayQueue {
private:
    T* data_;
    int head_;
    int tail_;
    int size_;
    int capacity_;

    void resize(int newCap) {
        T* next = new T[newCap];
        for (int i = 0; i < size_; ++i) {
            next[i] = data_[(head_ + i) % capacity_];
        }
        delete[] data_;
        data_ = next;
        head_ = 0;
        tail_ = size_;
        capacity_ = newCap;
    }

public:
    explicit CircularArrayQueue(int cap = 16)
        : data_(new T[cap > 0 ? cap : 16]), head_(0), tail_(0), size_(0), capacity_(cap > 0 ? cap : 16) {}

    CircularArrayQueue(const CircularArrayQueue& other)
        : data_(new T[other.capacity_]), head_(0), tail_(other.size_), size_(other.size_), capacity_(other.capacity_) {
        for (int i = 0; i < size_; ++i) {
            data_[i] = other.data_[(other.head_ + i) % other.capacity_];
        }
    }

    CircularArrayQueue& operator=(const CircularArrayQueue& other) {
        if (this == &other) return *this;
        T* next = new T[other.capacity_];
        for (int i = 0; i < other.size_; ++i) {
            next[i] = other.data_[(other.head_ + i) % other.capacity_];
        }
        delete[] data_;
        data_ = next;
        head_ = 0;
        tail_ = other.size_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        return *this;
    }

    ~CircularArrayQueue() { delete[] data_; }

    void enqueue(const T& item) {
        if (size_ == capacity_) resize(capacity_ * 2);
        data_[tail_] = item;
        tail_ = (tail_ + 1) % capacity_;
        ++size_;
    }

    T dequeue() {
        if (empty()) throw std::out_of_range("CircularArrayQueue::dequeue on empty queue");
        T val = data_[head_];
        head_ = (head_ + 1) % capacity_;
        --size_;
        return val;
    }

    const T& front() const {
        if (empty()) throw std::out_of_range("CircularArrayQueue::front on empty queue");
        return data_[head_];
    }

    template <typename Visitor>
    void traverse(Visitor fn) const {
        for (int i = 0; i < size_; ++i) {
            fn(data_[(head_ + i) % capacity_]);
        }
    }

    void clear() {
        head_ = tail_ = size_ = 0;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

template <typename T>
struct QueueNode {
    T data;
    QueueNode* next;
    explicit QueueNode(const T& val) : data(val), next(nullptr) {}
};

/**
 * Queue implemented with singly-linked nodes (head + tail).
 * Enqueue/Dequeue/Front: O(1) worst-case.
 */
template <typename T>
class LinkedQueue {
private:
    QueueNode<T>* head_;
    QueueNode<T>* tail_;
    int size_;

    void copyFrom(const LinkedQueue& other) {
        QueueNode<T>* curr = other.head_;
        while (curr) {
            enqueue(curr->data);
            curr = curr->next;
        }
    }

public:
    LinkedQueue() : head_(nullptr), tail_(nullptr), size_(0) {}

    LinkedQueue(const LinkedQueue& other) : head_(nullptr), tail_(nullptr), size_(0) {
        copyFrom(other);
    }

    LinkedQueue& operator=(const LinkedQueue& other) {
        if (this == &other) return *this;
        clear();
        copyFrom(other);
        return *this;
    }

    ~LinkedQueue() { clear(); }

    void enqueue(const T& item) {
        QueueNode<T>* node = new QueueNode<T>(item);
        if (!tail_) {
            head_ = tail_ = node;
        } else {
            tail_->next = node;
            tail_ = node;
        }
        ++size_;
    }

    T dequeue() {
        if (!head_) throw std::out_of_range("LinkedQueue::dequeue on empty queue");
        QueueNode<T>* node = head_;
        T val = node->data;
        head_ = head_->next;
        if (!head_) tail_ = nullptr;
        delete node;
        --size_;
        return val;
    }

    const T& front() const {
        if (!head_) throw std::out_of_range("LinkedQueue::front on empty queue");
        return head_->data;
    }

    template <typename Visitor>
    void traverse(Visitor fn) const {
        QueueNode<T>* curr = head_;
        while (curr) {
            fn(curr->data);
            curr = curr->next;
        }
    }

    void clear() {
        while (head_) {
            QueueNode<T>* nxt = head_->next;
            delete head_;
            head_ = nxt;
        }
        tail_ = nullptr;
        size_ = 0;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_QUEUES_H
