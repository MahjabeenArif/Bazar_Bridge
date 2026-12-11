#ifndef BAZAARBRIDGE_HASH_TABLE_H
#define BAZAARBRIDGE_HASH_TABLE_H

#include "DynamicArray.h"
#include <string>

namespace bb {
namespace dsa {

template <typename V>
struct HashBucketNode {
    std::string key;
    V value;
    HashBucketNode* next;

    HashBucketNode(const std::string& k, const V& v, HashBucketNode* nxt)
        : key(k), value(v), next(nxt) {}
};

/**
 * Custom Hash Table using separate chaining (linked buckets) and DJB2 hashing.
 * Average lookup/insert/remove: O(1); Worst-case: O(n).
 */
template <typename V>
class HashTable {
private:
    HashBucketNode<V>** buckets_;
    int bucketCount_;
    int size_;
    int collisionCount_;

    static unsigned long hashString(const std::string& key) {
        unsigned long hash = 5381;
        for (std::size_t i = 0; i < key.size(); ++i) {
            hash = ((hash << 5) + hash) + static_cast<unsigned char>(key[i]);
        }
        return hash;
    }

    int bucketIndex(const std::string& key, int mod) const {
        return static_cast<int>(hashString(key) % static_cast<unsigned long>(mod));
    }

    void rehash(int newBucketCount) {
        HashBucketNode<V>** newBuckets = new HashBucketNode<V>*[newBucketCount];
        for (int i = 0; i < newBucketCount; ++i) newBuckets[i] = nullptr;

        collisionCount_ = 0;
        for (int i = 0; i < bucketCount_; ++i) {
            HashBucketNode<V>* curr = buckets_[i];
            while (curr) {
                HashBucketNode<V>* nxt = curr->next;
                int idx = bucketIndex(curr->key, newBucketCount);
                if (newBuckets[idx] != nullptr) ++collisionCount_;
                curr->next = newBuckets[idx];
                newBuckets[idx] = curr;
                curr = nxt;
            }
        }
        delete[] buckets_;
        buckets_ = newBuckets;
        bucketCount_ = newBucketCount;
    }

public:
    explicit HashTable(int initialBuckets = 31)
        : buckets_(nullptr), bucketCount_(initialBuckets > 7 ? initialBuckets : 31), size_(0), collisionCount_(0) {
        buckets_ = new HashBucketNode<V>*[bucketCount_];
        for (int i = 0; i < bucketCount_; ++i) buckets_[i] = nullptr;
    }

    ~HashTable() {
        clear();
        delete[] buckets_;
    }

    // Prevent accidental shallow copies; rebuild via keys if needed
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    void put(const std::string& key, const V& value) {
        if ((size_ + 1) * 4 >= bucketCount_ * 3) {
            rehash(bucketCount_ * 2 + 1);
        }
        int idx = bucketIndex(key, bucketCount_);
        HashBucketNode<V>* curr = buckets_[idx];
        while (curr) {
            if (curr->key == key) {
                curr->value = value;
                return;
            }
            curr = curr->next;
        }
        if (buckets_[idx] != nullptr) {
            ++collisionCount_;
        }
        buckets_[idx] = new HashBucketNode<V>(key, value, buckets_[idx]);
        ++size_;
    }

    V* find(const std::string& key, int* stepsOut = nullptr, int* bucketOut = nullptr) const {
        int idx = bucketIndex(key, bucketCount_);
        if (bucketOut) *bucketOut = idx;
        int steps = 0;
        HashBucketNode<V>* curr = buckets_[idx];
        while (curr) {
            ++steps;
            if (curr->key == key) {
                if (stepsOut) *stepsOut = steps;
                return &(curr->value);
            }
            curr = curr->next;
        }
        if (stepsOut) *stepsOut = steps > 0 ? steps : 1;
        return nullptr;
    }

    bool contains(const std::string& key) const {
        return find(key) != nullptr;
    }

    bool remove(const std::string& key) {
        int idx = bucketIndex(key, bucketCount_);
        HashBucketNode<V>* prev = nullptr;
        HashBucketNode<V>* curr = buckets_[idx];
        while (curr) {
            if (curr->key == key) {
                if (prev) prev->next = curr->next;
                else buckets_[idx] = curr->next;
                delete curr;
                --size_;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    void clear() {
        for (int i = 0; i < bucketCount_; ++i) {
            HashBucketNode<V>* curr = buckets_[i];
            while (curr) {
                HashBucketNode<V>* nxt = curr->next;
                delete curr;
                curr = nxt;
            }
            buckets_[i] = nullptr;
        }
        size_ = 0;
        collisionCount_ = 0;
    }

    DynamicArray<std::string> keys() const {
        DynamicArray<std::string> out(size_ > 0 ? size_ : 8);
        for (int i = 0; i < bucketCount_; ++i) {
            HashBucketNode<V>* curr = buckets_[i];
            while (curr) {
                out.pushBack(curr->key);
                curr = curr->next;
            }
        }
        return out;
    }

    int nonEmptyBuckets() const {
        int count = 0;
        for (int i = 0; i < bucketCount_; ++i) {
            if (buckets_[i] != nullptr) ++count;
        }
        return count;
    }

    int maxChainLength() const {
        int best = 0;
        for (int i = 0; i < bucketCount_; ++i) {
            int len = 0;
            HashBucketNode<V>* curr = buckets_[i];
            while (curr) {
                ++len;
                curr = curr->next;
            }
            if (len > best) best = len;
        }
        return best;
    }

    int size() const { return size_; }
    int bucketCount() const { return bucketCount_; }
    int collisionCount() const { return collisionCount_; }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_HASH_TABLE_H
