#ifndef BAZAARBRIDGE_CIRCULAR_LINKED_LIST_H
#define BAZAARBRIDGE_CIRCULAR_LINKED_LIST_H

#include <stdexcept>

namespace bb {
namespace dsa {

template <typename T>
struct CircularNode {
    T data;
    CircularNode* next;
    explicit CircularNode(const T& val) : data(val), next(nullptr) {}
};

/**
 * Custom Circular Linked List for rotating featured products and promotions.
 * Rotate Next: O(1), Full Traversal: O(n).
 */
template <typename T>
class CircularLinkedList {
private:
    CircularNode<T>* tail_;
    CircularNode<T>* cursor_;
    int size_;

    void copyFrom(const CircularLinkedList& other) {
        if (other.empty()) return;
        CircularNode<T>* start = other.tail_->next;
        CircularNode<T>* curr = start;
        do {
            append(curr->data);
            curr = curr->next;
        } while (curr != start);
    }

public:
    CircularLinkedList() : tail_(nullptr), cursor_(nullptr), size_(0) {}

    CircularLinkedList(const CircularLinkedList& other) : tail_(nullptr), cursor_(nullptr), size_(0) {
        copyFrom(other);
    }

    CircularLinkedList& operator=(const CircularLinkedList& other) {
        if (this == &other) return *this;
        clear();
        copyFrom(other);
        return *this;
    }

    ~CircularLinkedList() {
        clear();
    }

    void append(const T& val) {
        CircularNode<T>* node = new CircularNode<T>(val);
        if (!tail_) {
            node->next = node;
            tail_ = node;
            cursor_ = node;
        } else {
            node->next = tail_->next;
            tail_->next = node;
            tail_ = node;
        }
        ++size_;
    }

    T currentAndAdvance() {
        if (!cursor_) throw std::out_of_range("CircularLinkedList is empty");
        T val = cursor_->data;
        cursor_ = cursor_->next;
        return val;
    }

    const T& current() const {
        if (!cursor_) throw std::out_of_range("CircularLinkedList is empty");
        return cursor_->data;
    }

    void advance() {
        if (cursor_) cursor_ = cursor_->next;
    }

    template <typename Visitor>
    void traverseAll(Visitor fn) const {
        if (!tail_) return;
        CircularNode<T>* start = tail_->next;
        CircularNode<T>* curr = start;
        do {
            fn(curr->data);
            curr = curr->next;
        } while (curr != start);
    }

    void clear() {
        if (!tail_) return;
        CircularNode<T>* head = tail_->next;
        tail_->next = nullptr;
        CircularNode<T>* curr = head;
        while (curr) {
            CircularNode<T>* nxt = curr->next;
            delete curr;
            curr = nxt;
        }
        tail_ = nullptr;
        cursor_ = nullptr;
        size_ = 0;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_CIRCULAR_LINKED_LIST_H
