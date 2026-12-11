#ifndef BAZAARBRIDGE_SEARCHING_ALGORITHMS_H
#define BAZAARBRIDGE_SEARCHING_ALGORITHMS_H

#include "DynamicArray.h"
#include <algorithm>
#include <cctype>
#include <string>

namespace bb {
namespace dsa {

inline std::string toLowerCopy(const std::string& s) {
    std::string out = s;
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    }
    return out;
}

/**
 * Linear Search returning matching indices in DynamicArray<T>.
 * Time Complexity: O(n).
 */
template <typename T, typename Predicate>
DynamicArray<int> linearSearchAll(const DynamicArray<T>& arr, Predicate pred, int* stepsOut = nullptr) {
    DynamicArray<int> indices;
    int steps = 0;
    for (int i = 0; i < arr.size(); ++i) {
        ++steps;
        if (pred(arr[i])) {
            indices.pushBack(i);
        }
    }
    if (stepsOut) *stepsOut = steps;
    return indices;
}

/**
 * Binary Search on a sorted DynamicArray<T>.
 * KeyExtractor returns a comparable key; returns index or -1 if not found.
 * Time Complexity: O(log n).
 */
template <typename T, typename KeyType, typename KeyExtractor>
int binarySearchExact(const DynamicArray<T>& sortedArr,
                      const KeyType& target,
                      KeyExtractor extractKey,
                      int* stepsOut = nullptr) {
    int low = 0;
    int high = sortedArr.size() - 1;
    int steps = 0;
    while (low <= high) {
        ++steps;
        int mid = low + (high - low) / 2;
        KeyType midVal = extractKey(sortedArr[mid]);
        if (midVal == target) {
            if (stepsOut) *stepsOut = steps;
            return mid;
        }
        if (midVal < target) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    if (stepsOut) *stepsOut = steps;
    return -1;
}

/**
 * Binary Search prefix match for sorted string keys (case-insensitive),
 * returning all matching indices in O(log n + k).
 */
template <typename T, typename TitleExtractor>
DynamicArray<int> binarySearchPrefix(const DynamicArray<T>& sortedArr,
                                     const std::string& prefix,
                                     TitleExtractor extractTitle,
                                     int* stepsOut = nullptr) {
    DynamicArray<int> matches;
    std::string target = toLowerCopy(prefix);
    if (sortedArr.empty() || target.empty()) {
        if (stepsOut) *stepsOut = 0;
        return matches;
    }

    int low = 0;
    int high = sortedArr.size() - 1;
    int firstHit = sortedArr.size();
    int steps = 0;

    while (low <= high) {
        ++steps;
        int mid = low + (high - low) / 2;
        std::string key = toLowerCopy(extractTitle(sortedArr[mid]));
        if (key.compare(0, target.size(), target) >= 0) {
            firstHit = mid;
            high = mid - 1;
        } else {
            low = mid + 1;
        }
    }

    for (int i = firstHit; i < sortedArr.size(); ++i) {
        ++steps;
        std::string key = toLowerCopy(extractTitle(sortedArr[i]));
        if (key.compare(0, target.size(), target) == 0) {
            matches.pushBack(i);
        } else {
            break;
        }
    }

    if (stepsOut) *stepsOut = steps;
    return matches;
}

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_SEARCHING_ALGORITHMS_H
