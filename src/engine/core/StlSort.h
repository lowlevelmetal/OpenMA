#pragma once

// STLport's std::sort, as the original's code links it (STLport 4.x, the
// library the executable carries): an introsort whose depth limit is twice
// floor(log2 n), median-of-three pivots, partitions down to 16 elements, a
// heapsort (partial_sort) where the depth runs out, then one insertion sort
// over the whole range (the first 16 elements guarded, the rest unguarded).
//
// std::sort of the C++ library OpenMA builds with is not this algorithm, and
// std::sort is not stable: elements the comparison calls equal end up in an
// order that depends on the algorithm. Where that order is observable (the
// render queue's draw order, local/re/maps/scene.md 6.3; any sorted entity
// list) the port sorts with stlport::sort, which visits and moves elements
// exactly as the original does (local/re/port/PLAN.md 4.8).
//
// The instances in the executable are the render queue's (unit E08):
//   MA 0x0005aef0, 0x0005af40, 0x0005af90 sort (one per comparison)
//   MA 0x0005ab30, 0x0005ac30, 0x0005ae40 __introsort_loop
//   MA 0x0005a770, 0x0005a7c0, 0x0005a810 __final_insertion_sort
//   MA 0x0005a470, 0x0005a4d0, 0x0005a530 __insertion_sort
//   MA 0x0005a2a0, 0x0005a320, 0x0005a3d0 __linear_insert (the comparison
//     inlined; named <Strategy>::InsertStep)
//   MA 0x0005a860, 0x0005a920, 0x0005aa20 partial_sort
//   MA 0x0005a590, 0x0005a630, 0x0005a6d0 sort_heap
// and, in the address range the plan gives unit E10, the helpers they call:
//   MA 0x000596e0, 0x00059740, 0x000597d0 __unguarded_linear_insert
//   MA 0x000598e0 copy_backward
//   MA 0x00059aa0, 0x00059af0, 0x00059b40 __unguarded_insertion_sort
//   MA 0x00059b90, 0x00059c50, 0x00059d60 __adjust_heap
//   MA 0x00059850, 0x00059930, 0x000599f0 __push_heap
//   MA 0x00059e60, 0x00059ef0, 0x00059fe0 __unguarded_partition
//   MA 0x00059650 __median (the by-mesh comparison's, which calls the
//     comparison MA 0x00059600; the other two inline both)
//   MA 0x0005a0c0, 0x0005a160, 0x0005a200 make_heap

#include <cstddef>
#include <iterator>
#include <utility>

namespace ma::engine::stlport {

namespace detail {

// STLport's __stl_threshold.
inline constexpr std::ptrdiff_t kThreshold = 16;

// __lg: floor(log2 n) for n >= 1.
constexpr std::ptrdiff_t lg(std::ptrdiff_t n) {
    std::ptrdiff_t k = 0;
    for (; n != 1; n >>= 1)
        ++k;
    return k;
}

// __median: the middle one of a, b, c by comp.
template <typename T, typename Compare>
const T& median(const T& a, const T& b, const T& c, Compare& comp) {
    if (comp(a, b)) {
        if (comp(b, c))
            return b;
        if (comp(a, c))
            return c;
        return a;
    }
    if (comp(a, c))
        return a;
    if (comp(b, c))
        return c;
    return b;
}

// __unguarded_partition
template <typename It, typename T, typename Compare>
It unguardedPartition(It first, It last, const T& pivot, Compare& comp) {
    for (;;) {
        while (comp(*first, pivot))
            ++first;
        --last;
        while (comp(pivot, *last))
            --last;
        if (!(first < last))
            return first;
        std::iter_swap(first, last);
        ++first;
    }
}

// __unguarded_linear_insert: moves `value` down from `last` while it
// compares before its predecessor.
template <typename It, typename T, typename Compare>
void unguardedLinearInsert(It last, T value, Compare& comp) {
    It next = last;
    --next;
    while (comp(value, *next)) {
        *last = std::move(*next);
        last = next;
        --next;
    }
    *last = std::move(value);
}

// __linear_insert: an element before the first goes to the front (the
// others shifted up by copy_backward), any other one is inserted unguarded.
template <typename It, typename T, typename Compare>
void linearInsert(It first, It last, T value, Compare& comp) {
    if (comp(value, *first)) {
        std::move_backward(first, last, last + 1);
        *first = std::move(value);
    } else {
        unguardedLinearInsert(last, std::move(value), comp);
    }
}

// __insertion_sort
template <typename It, typename Compare>
void insertionSort(It first, It last, Compare& comp) {
    if (first == last)
        return;
    for (It i = first + 1; i != last; ++i)
        linearInsert(first, i, typename std::iterator_traits<It>::value_type(*i), comp);
}

// __unguarded_insertion_sort
template <typename It, typename Compare>
void unguardedInsertionSort(It first, It last, Compare& comp) {
    for (It i = first; i != last; ++i)
        unguardedLinearInsert(i, typename std::iterator_traits<It>::value_type(*i), comp);
}

// __final_insertion_sort
template <typename It, typename Compare>
void finalInsertionSort(It first, It last, Compare& comp) {
    if (last - first > kThreshold) {
        insertionSort(first, first + kThreshold, comp);
        unguardedInsertionSort(first + kThreshold, last, comp);
    } else {
        insertionSort(first, last, comp);
    }
}

// __push_heap
template <typename It, typename T, typename Compare>
void pushHeap(It first, std::ptrdiff_t holeIndex, std::ptrdiff_t topIndex, T value, Compare& comp) {
    std::ptrdiff_t parent = (holeIndex - 1) / 2;
    while (holeIndex > topIndex && comp(*(first + parent), value)) {
        *(first + holeIndex) = std::move(*(first + parent));
        holeIndex = parent;
        parent = (holeIndex - 1) / 2;
    }
    *(first + holeIndex) = std::move(value);
}

// __adjust_heap
template <typename It, typename T, typename Compare>
void adjustHeap(It first, std::ptrdiff_t holeIndex, std::ptrdiff_t len, T value, Compare& comp) {
    const std::ptrdiff_t topIndex = holeIndex;
    std::ptrdiff_t secondChild = 2 * holeIndex + 2;
    while (secondChild < len) {
        if (comp(*(first + secondChild), *(first + (secondChild - 1))))
            --secondChild;
        *(first + holeIndex) = std::move(*(first + secondChild));
        holeIndex = secondChild;
        secondChild = 2 * (secondChild + 1);
    }
    if (secondChild == len) {
        *(first + holeIndex) = std::move(*(first + (secondChild - 1)));
        holeIndex = secondChild - 1;
    }
    pushHeap(first, holeIndex, topIndex, std::move(value), comp);
}

// make_heap
template <typename It, typename Compare>
void makeHeap(It first, It last, Compare& comp) {
    const std::ptrdiff_t len = last - first;
    if (len < 2)
        return;
    std::ptrdiff_t parent = (len - 2) / 2;
    for (;;) {
        adjustHeap(first, parent, len, typename std::iterator_traits<It>::value_type(*(first + parent)),
                   comp);
        if (parent == 0)
            return;
        --parent;
    }
}

// __pop_heap: the top moves to `result`, `value` (what was there) sinks in.
template <typename It, typename T, typename Compare>
void popHeap(It first, It last, It result, T value, Compare& comp) {
    *result = std::move(*first);
    adjustHeap(first, 0, last - first, std::move(value), comp);
}

// sort_heap
template <typename It, typename Compare>
void sortHeap(It first, It last, Compare& comp) {
    while (last - first > 1) {
        --last;
        popHeap(first, last, last, typename std::iterator_traits<It>::value_type(*last), comp);
    }
}

// partial_sort
template <typename It, typename Compare>
void partialSort(It first, It middle, It last, Compare& comp) {
    makeHeap(first, middle, comp);
    for (It i = middle; i < last; ++i) {
        if (comp(*i, *first))
            popHeap(first, middle, i, typename std::iterator_traits<It>::value_type(*i), comp);
    }
    sortHeap(first, middle, comp);
}

// __introsort_loop
template <typename It, typename Compare>
void introsortLoop(It first, It last, std::ptrdiff_t depthLimit, Compare& comp) {
    while (last - first > kThreshold) {
        if (depthLimit == 0) {
            partialSort(first, last, last, comp);
            return;
        }
        --depthLimit;
        const typename std::iterator_traits<It>::value_type pivot(
            median(*first, *(first + (last - first) / 2), *(last - 1), comp));
        const It cut = unguardedPartition(first, last, pivot, comp);
        introsortLoop(cut, last, depthLimit, comp);
        last = cut;
    }
}

} // namespace detail

// sort: random-access iterators, comp(a, b) true when a goes before b.
template <typename It, typename Compare>
void sort(It first, It last, Compare comp) {
    if (first != last) {
        detail::introsortLoop(first, last, detail::lg(last - first) * 2, comp);
        detail::finalInsertionSort(first, last, comp);
    }
}

} // namespace ma::engine::stlport
