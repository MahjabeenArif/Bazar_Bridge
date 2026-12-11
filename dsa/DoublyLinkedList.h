#ifndef BAZAARBRIDGE_DOUBLY_LINKED_LIST_H
#define BAZAARBRIDGE_DOUBLY_LINKED_LIST_H

namespace bb {
namespace dsa {

template <typename T>
struct DoublyNode {
    T data;
    DoublyNode* prev;
    DoublyNode* next;
    explicit DoublyNode(const T& val) : data(val), prev(nullptr), next(nullptr) {}
};

/**
 * Custom Doubly Linked List supporting O(1) known-node insert/delete
 * and bidirectional traversal. Used for Recently Viewed Products & two-way history.
 */
template <typename T>
class DoublyLinkedList {
private:
    DoublyNode<T>* head_;
    DoublyNode<T>* tail_;
    int size_;

    void copyFrom(const DoublyLinkedList& other) {
        DoublyNode<T>* curr = other.head_;
        while (curr != nullptr) {
            pushBack(curr->data);
            curr = curr->next;
        }
    }

public:
    DoublyLinkedList() : head_(nullptr), tail_(nullptr), size_(0) {}

    DoublyLinkedList(const DoublyLinkedList& other) : head_(nullptr), tail_(nullptr), size_(0) {
        copyFrom(other);
    }

    DoublyLinkedList& operator=(const DoublyLinkedList& other) {
        if (this == &other) return *this;
        clear();
        copyFrom(other);
        return *this;
    }

    ~DoublyLinkedList() {
        clear();
    }

    DoublyNode<T>* pushFront(const T& val) {
        DoublyNode<T>* node = new DoublyNode<T>(val);
        node->next = head_;
        if (head_) head_->prev = node;
        head_ = node;
        if (!tail_) tail_ = node;
        ++size_;
        return node;
    }

    DoublyNode<T>* pushBack(const T& val) {
        DoublyNode<T>* node = new DoublyNode<T>(val);
        node->prev = tail_;
        if (tail_) tail_->next = node;
        tail_ = node;
        if (!head_) head_ = node;
        ++size_;
        return node;
    }

    void removeNode(DoublyNode<T>* node) {
        if (!node) return;
        if (node->prev) node->prev->next = node->next;
        else head_ = node->next;

        if (node->next) node->next->prev = node->prev;
        else tail_ = node->prev;

        delete node;
        --size_;
    }

    void popBack() {
        if (tail_) removeNode(tail_);
    }

    DoublyNode<T>* find(const T& val, int* stepsOut = nullptr) const {
        int steps = 0;
        DoublyNode<T>* curr = head_;
        while (curr != nullptr) {
            ++steps;
            if (curr->data == val) {
                if (stepsOut) *stepsOut = steps;
                return curr;
            }
            curr = curr->next;
        }
        if (stepsOut) *stepsOut = steps;
        return nullptr;
    }

    /**
     * Inserts val at front, deduplicating if already present, capped at maxSize.
     */
    void pushUniqueFront(const T& val, int maxSize, int* stepsOut = nullptr) {
        DoublyNode<T>* existing = find(val, stepsOut);
        if (existing) {
            removeNode(existing);
        }
        pushFront(val);
        while (size_ > maxSize) {
            popBack();
        }
    }

    template <typename Visitor>
    void traverseForward(Visitor fn) const {
        DoublyNode<T>* curr = head_;
        while (curr) {
            fn(curr->data);
            curr = curr->next;
        }
    }

    template <typename Visitor>
    void traverseBackward(Visitor fn) const {
        DoublyNode<T>* curr = tail_;
        while (curr) {
            fn(curr->data);
            curr = curr->prev;
        }
    }

    void clear() {
        DoublyNode<T>* curr = head_;
        while (curr) {
            DoublyNode<T>* nxt = curr->next;
            delete curr;
            curr = nxt;
        }
        head_ = tail_ = nullptr;
        size_ = 0;
    }

    DoublyNode<T>* head() const { return head_; }
    DoublyNode<T>* tail() const { return tail_; }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_DOUBLY_LINKED_LIST_H
