#pragma once

#include <cstddef>
#include <cstdint>

// ====================================================================================
// TEAlgorithm - Native Engine Sorting & Algorithmic Utilities
// ====================================================================================

// 1. Insertion Sort (Fast for small count <= 16 and nearly-sorted arrays, stable)
template <typename T, typename Predicate> inline void TEInsertionSort(T *data, size_t count, Predicate pred)
{
    for (size_t i = 1; i < count; ++i)
    {
        T key = data[i];
        size_t j = i;
        while (j > 0 && pred(key, data[j - 1]))
        {
            data[j] = data[j - 1];
            --j;
        }
        data[j] = key;
    }
}

template <typename T, typename Predicate> inline void TEHeapify(T *data, size_t n, size_t i, Predicate pred)
{
    size_t largest = i;
    size_t left = 2 * i + 1;
    size_t right = 2 * i + 2;

    if (left < n && pred(data[largest], data[left]))
        largest = left;

    if (right < n && pred(data[largest], data[right]))
        largest = right;

    if (largest != i)
    {
        T temp = data[i];
        data[i] = data[largest];
        data[largest] = temp;
        TEHeapify(data, n, largest, pred);
    }
}

template <typename T, typename Predicate> inline void TEHeapSort(T *data, size_t count, Predicate pred)
{
    for (intptr_t i = (intptr_t)(count / 2) - 1; i >= 0; --i)
        TEHeapify(data, count, (size_t)i, pred);

    for (intptr_t i = (intptr_t)count - 1; i > 0; --i)
    {
        T temp = data[0];
        data[0] = data[i];
        data[i] = temp;
        TEHeapify(data, (size_t)i, 0, pred);
    }
}

template <typename T, typename Predicate>
inline void TEIntroSortLoop(T *data, size_t count, int maxDepth, Predicate pred)
{
    while (count > 16)
    {
        if (maxDepth == 0)
        {
            TEHeapSort(data, count, pred);
            return;
        }
        --maxDepth;

        // Median-of-three pivot
        size_t mid = count / 2;
        if (pred(data[mid], data[0]))
        {
            T tmp = data[0];
            data[0] = data[mid];
            data[mid] = tmp;
        }
        if (pred(data[count - 1], data[0]))
        {
            T tmp = data[0];
            data[0] = data[count - 1];
            data[count - 1] = tmp;
        }
        if (pred(data[count - 1], data[mid]))
        {
            T tmp = data[mid];
            data[mid] = data[count - 1];
            data[count - 1] = tmp;
        }

        T pivot = data[mid];
        size_t i = 0;
        size_t j = count - 1;
        while (true)
        {
            while (pred(data[i], pivot))
                ++i;
            while (pred(pivot, data[j]))
                --j;
            if (i >= j)
                break;
            T tmp = data[i];
            data[i] = data[j];
            data[j] = tmp;
            ++i;
            --j;
        }

        // Recurse on smaller partition, loop on larger
        if (i < count - i)
        {
            TEIntroSortLoop(data, i, maxDepth, pred);
            data += i;
            count -= i;
        }
        else
        {
            TEIntroSortLoop(data + i, count - i, maxDepth, pred);
            count = i;
        }
    }
    TEInsertionSort(data, count, pred);
}

// 2. High-Performance Introsort (General Purpose Unstable Sort, O(N log N) guaranteed)
template <typename T, typename Predicate> inline void TESort(T *data, size_t count, Predicate pred)
{
    if (!data || count <= 1)
        return;

    int maxDepth = 0;
    for (size_t temp = count; temp > 1; temp >>= 1)
        maxDepth += 2;

    TEIntroSortLoop(data, count, maxDepth, pred);
}

template <typename T> inline void TESort(T *data, size_t count)
{
    TESort(data, count, [](const T &a, const T &b) { return a < b; });
}

// 3. In-Place Stable Sort (Guaranteed stability for UI, scene hierarchies, layers)
template <typename T, typename Predicate> inline void TEStableSort(T *data, size_t count, Predicate pred)
{
    if (!data || count <= 1)
        return;

    if (count <= 32)
    {
        TEInsertionSort(data, count, pred);
        return;
    }

    size_t mid = count / 2;
    TEStableSort(data, mid, pred);
    TEStableSort(data + mid, count - mid, pred);

    // In-place merge of data[0..mid-1] and data[mid..count-1]
    size_t left = 0;
    size_t right = mid;
    while (left < right && right < count)
    {
        if (pred(data[right], data[left]))
        {
            T val = data[right];
            size_t idx = right;
            while (idx != left)
            {
                data[idx] = data[idx - 1];
                --idx;
            }
            data[left] = val;
            ++left;
            ++right;
        }
        else
        {
            ++left;
        }
    }
}

template <typename T> inline void TEStableSort(T *data, size_t count)
{
    TEStableSort(data, count, [](const T &a, const T &b) { return a < b; });
}
