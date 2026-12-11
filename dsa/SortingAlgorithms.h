#ifndef BAZAARBRIDGE_SORTING_ALGORITHMS_H
#define BAZAARBRIDGE_SORTING_ALGORITHMS_H

#include "DynamicArray.h"
#include <utility>

namespace bb {
namespace dsa {

struct SortStats {
    int comparisons;
    int swapsOrMoves;

    SortStats() : comparisons(0), swapsOrMoves(0) {}
};

/**
 * Bubble Sort on DynamicArray<T>.
 * Time Complexity: O(n^2) average/worst, O(n) best when already sorted.
 */
template <typename T, typename Comparator>
SortStats bubbleSort(DynamicArray<T>& arr, Comparator cmp) {
    SortStats stats;
    int n = arr.size();
    for (int i = 0; i < n - 1; ++i) {
        bool swapped = false;
        for (int j = 0; j < n - i - 1; ++j) {
            ++stats.comparisons;
            if (cmp(arr[j + 1], arr[j])) {
                T tmp = std::move(arr[j]);
                arr[j] = std::move(arr[j + 1]);
                arr[j + 1] = std::move(tmp);
                ++stats.swapsOrMoves;
                swapped = true;
            }
        }
        if (!swapped) break;
    }
    return stats;
}

/**
 * Insertion Sort on DynamicArray<T>.
 * Time Complexity: O(n^2) worst/average, O(n) best.
 */
template <typename T, typename Comparator>
SortStats insertionSort(DynamicArray<T>& arr, Comparator cmp) {
    SortStats stats;
    int n = arr.size();
    for (int i = 1; i < n; ++i) {
        T key = std::move(arr[i]);
        int j = i - 1;
        while (j >= 0) {
            ++stats.comparisons;
            if (cmp(key, arr[j])) {
                arr[j + 1] = std::move(arr[j]);
                ++stats.swapsOrMoves;
                --j;
            } else {
                break;
            }
        }
        arr[j + 1] = std::move(key);
        ++stats.swapsOrMoves;
    }
    return stats;
}

namespace detail {

template <typename T, typename Comparator>
void mergeRange(DynamicArray<T>& arr, int left, int mid, int right, Comparator cmp, SortStats& stats) {
    int n1 = mid - left + 1;
    int n2 = right - mid;

    DynamicArray<T> L(n1);
    DynamicArray<T> R(n2);
    for (int i = 0; i < n1; ++i) L.pushBack(arr[left + i]);
    for (int j = 0; j < n2; ++j) R.pushBack(arr[mid + 1 + j]);

    int i = 0, j = 0, k = left;
    while (i < n1 && j < n2) {
        ++stats.comparisons;
        if (!cmp(R[j], L[i])) {
            arr[k++] = std::move(L[i++]);
        } else {
            arr[k++] = std::move(R[j++]);
        }
        ++stats.swapsOrMoves;
    }
    while (i < n1) {
        arr[k++] = std::move(L[i++]);
        ++stats.swapsOrMoves;
    }
    while (j < n2) {
        arr[k++] = std::move(R[j++]);
        ++stats.swapsOrMoves;
    }
}

template <typename T, typename Comparator>
void mergeSortRec(DynamicArray<T>& arr, int left, int right, Comparator cmp, SortStats& stats) {
    if (left >= right) return;
    int mid = left + (right - left) / 2;
    mergeSortRec(arr, left, mid, cmp, stats);
    mergeSortRec(arr, mid + 1, right, cmp, stats);
    mergeRange(arr, left, mid, right, cmp, stats);
}

} // namespace detail

/**
 * Merge Sort on DynamicArray<T>.
 * Time Complexity: O(n log n) guaranteed.
 */
template <typename T, typename Comparator>
SortStats mergeSort(DynamicArray<T>& arr, Comparator cmp) {
    SortStats stats;
    if (arr.size() > 1) {
        detail::mergeSortRec(arr, 0, arr.size() - 1, cmp, stats);
    }
    return stats;
}

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_SORTING_ALGORITHMS_H
