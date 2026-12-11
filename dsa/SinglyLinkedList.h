#ifndef BAZAARBRIDGE_SINGLY_LINKED_LIST_H
#define BAZAARBRIDGE_SINGLY_LINKED_LIST_H

#include <stdexcept>

namespace bb {
namespace dsa {

template <typename T>
struct SinglyNode {
    T data;
    SinglyNode* next;
    explicit SinglyNode(const T& val) : data(val), next(nullptr) {}
};

/**
 * Custom Singly Linked List with head & tail pointers.
 * Append: O(1), Prepend: O(1), Search/Remove: O(n).
 */
template <typename T>
class SinglyLinkedList {
private:
    SinglyNode<T>* head_;
    SinglyNode<T>* tail_;
    int size_;

    void copyFrom(const SinglyLinkedList& other) {
        SinglyNode<T>* curr = other.head_;
        while (curr != nullptr) {
            append(curr->data);
            curr = curr->next;
        }
    }

public:
    SinglyLinkedList() : head_(nullptr), tail_(nullptr), size_(0) {}

    SinglyLinkedList(const SinglyLinkedList& other) : head_(nullptr), tail_(nullptr), size_(0) {
        copyFrom(other);
    }

    SinglyLinkedList& operator=(const SinglyLinkedList& other) {
        if (this == &other) return *this;
        clear();
        copyFrom(other);
        return *this;
    }

    ~SinglyLinkedList() {
        clear();
    }

    void append(const T& val) {
        SinglyNode<T>* node = new SinglyNode<T>(val);
        if (!head_) {
            head_ = tail_ = node;
        } else {
            tail_->next = node;
            tail_ = node;
        }
        ++size_;
    }

    void prepend(const T& val) {
        SinglyNode<T>* node = new SinglyNode<T>(val);
        node->next = head_;
        head_ = node;
        if (!tail_) tail_ = node;
        ++size_;
    }

    bool removeFirst(const T& val) {
        SinglyNode<T>* prev = nullptr;
        SinglyNode<T>* curr = head_;
        while (curr != nullptr) {
            if (curr->data == val) {
                if (prev) prev->next = curr->next;
                else head_ = curr->next;
                if (curr == tail_) tail_ = prev;
                delete curr;
                --size_;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    template <typename Predicate>
    SinglyNode<T>* findIf(Predicate pred, int* stepsOut = nullptr) const {
        int steps = 0;
        SinglyNode<T>* curr = head_;
        while (curr != nullptr) {
            ++steps;
            if (pred(curr->data)) {
                if (stepsOut) *stepsOut = steps;
                return curr;
            }
            curr = curr->next;
        }
        if (stepsOut) *stepsOut = steps;
        return nullptr;
    }

    template <typename Visitor>
    void traverse(Visitor fn) const {
        SinglyNode<T>* curr = head_;
        while (curr != nullptr) {
            fn(curr->data);
            curr = curr->next;
        }
    }

    void clear() {
        SinglyNode<T>* curr = head_;
        while (curr != nullptr) {
            SinglyNode<T>* nxt = curr->next;
            delete curr;
            curr = nxt;
        }
        head_ = tail_ = nullptr;
        size_ = 0;
    }

    SinglyNode<T>* head() const { return head_; }
    SinglyNode<T>* tail() const { return tail_; }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_SINGLY_LINKED_LIST_H
