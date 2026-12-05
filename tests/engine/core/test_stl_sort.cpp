// Unit E08: STLport's std::sort as the original's render queue links it
// (engine/core/StlSort.h; MA 0x0005aef0 and its helpers,
// docs/parity/E08-scene-rendering.md). The port is checked against a
// reference written independently here (index based, recursive) from the
// same algorithm, on keys with many ties, where the permutation the
// algorithm leaves is observable.
#include "engine/core/StlSort.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

using namespace ma::engine;

namespace {

// A key that compares only on `key`; `id` records where an element came
// from, so that the order of ties is visible.
struct Elem {
    int key = 0;
    int id = 0;
};

bool less(const Elem& a, const Elem& b) {
    return a.key < b.key;
}

// The reference: STLport 4's sort over an index range of a vector.
class Reference {
public:
    explicit Reference(std::vector<Elem>& v) : m_v(v) {}

    bool usedHeapsort = false;

    void sort() {
        const int n = static_cast<int>(m_v.size());
        if (n == 0)
            return;
        int depth = 0;
        for (int k = n; k != 1; k >>= 1)
            ++depth;
        introsort(0, n, depth * 2);
        if (n > 16) {
            insertion(0, 16);
            for (int i = 16; i < n; ++i)
                unguardedInsert(i, m_v[static_cast<std::size_t>(i)]);
        } else {
            insertion(0, n);
        }
    }

private:
    Elem& at(int i) { return m_v[static_cast<std::size_t>(i)]; }

    void unguardedInsert(int last, Elem value) {
        int next = last - 1;
        while (less(value, at(next))) {
            at(last) = at(next);
            last = next;
            --next;
        }
        at(last) = value;
    }

    void insertion(int first, int last) {
        if (first == last)
            return;
        for (int i = first + 1; i != last; ++i) {
            const Elem value = at(i);
            if (less(value, at(first))) {
                for (int j = i; j > first; --j)
                    at(j) = at(j - 1);
                at(first) = value;
            } else {
                unguardedInsert(i, value);
            }
        }
    }

    Elem median(const Elem& a, const Elem& b, const Elem& c) {
        if (less(a, b)) {
            if (less(b, c))
                return b;
            return less(a, c) ? c : a;
        }
        if (less(a, c))
            return a;
        return less(b, c) ? c : b;
    }

    int partition(int first, int last, const Elem& pivot) {
        for (;;) {
            while (less(at(first), pivot))
                ++first;
            --last;
            while (less(pivot, at(last)))
                --last;
            if (!(first < last))
                return first;
            std::swap(at(first), at(last));
            ++first;
        }
    }

    // __adjust_heap with __push_heap, on the heap at `base`.
    void adjust(int base, int hole, int len, Elem value) {
        const int top = hole;
        int second = 2 * hole + 2;
        while (second < len) {
            if (less(at(base + second), at(base + second - 1)))
                --second;
            at(base + hole) = at(base + second);
            hole = second;
            second = 2 * (second + 1);
        }
        if (second == len) {
            at(base + hole) = at(base + second - 1);
            hole = second - 1;
        }
        int parent = (hole - 1) / 2;
        while (hole > top && less(at(base + parent), value)) {
            at(base + hole) = at(base + parent);
            hole = parent;
            parent = (hole - 1) / 2;
        }
        at(base + hole) = value;
    }

    void heapSort(int first, int last) {
        const int len = last - first;
        if (len >= 2) {
            for (int parent = (len - 2) / 2;; --parent) {
                adjust(first, parent, len, at(first + parent));
                if (parent == 0)
                    break;
            }
        }
        // partial_sort(first, last, last): no element beyond the heap.
        for (int end = last; end - first > 1;) {
            --end;
            const Elem value = at(end);
            at(end) = at(first);
            adjust(first, 0, end - first, value);
        }
    }

    void introsort(int first, int last, int depth) {
        while (last - first > 16) {
            if (depth == 0) {
                usedHeapsort = true;
                heapSort(first, last);
                return;
            }
            --depth;
            const Elem pivot = median(at(first), at(first + (last - first) / 2), at(last - 1));
            const int cut = partition(first, last, pivot);
            introsort(cut, last, depth);
            last = cut;
        }
    }

    std::vector<Elem>& m_v;
};

std::vector<Elem> randomElems(std::mt19937& rng, int n, int keys) {
    std::uniform_int_distribution<int> key(0, keys - 1);
    std::vector<Elem> v(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        v[static_cast<std::size_t>(i)] = {key(rng), i};
    return v;
}

void expectSamePermutation(const std::vector<Elem>& a, const std::vector<Elem>& b) {
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        EXPECT_EQ(a[i].key, b[i].key) << "at " << i;
        EXPECT_EQ(a[i].id, b[i].id) << "at " << i;
    }
}

} // namespace

// MA 0x0005aef0 std_sort_FrontToBack (and its twins): the same permutation
// as the reference on random keys with many ties, at sizes around the
// insertion-sort threshold (16) and well above it.
TEST(StlSort, MatchesTheReferenceOnKeysWithTies) {
    std::mt19937 rng(4357);
    for (const int n : {0, 1, 2, 3, 15, 16, 17, 31, 32, 33, 100, 257, 1000, 4096}) {
        for (const int keys : {1, 2, 5, 50, 100000}) {
            std::vector<Elem> ported = randomElems(rng, n, keys);
            std::vector<Elem> reference = ported;
            stlport::sort(ported.begin(), ported.end(), &less);
            Reference(reference).sort();
            SCOPED_TRACE(testing::Message() << "n " << n << " keys " << keys);
            expectSamePermutation(ported, reference);
            EXPECT_TRUE(std::is_sorted(ported.begin(), ported.end(), &less));
        }
    }
}

// MA 0x0005a860 (partial_sort, where the introsort's depth runs out): an
// input built against median-of-three pivots drives the recursion to its
// depth limit; the heapsort fallback still gives the reference's
// permutation.
TEST(StlSort, HeapsortFallbackMatchesTheReference) {
    // The "median of three killer" sequence (Musser): every pivot is the
    // second smallest element, so each partition removes only two.
    const int n = 2048;
    std::vector<Elem> killer(static_cast<std::size_t>(n));
    const int k = n / 2;
    for (int i = 1; i <= k; ++i) {
        if (i % 2 == 1) {
            killer[static_cast<std::size_t>(i - 1)].key = i;
            killer[static_cast<std::size_t>(i)].key = k + i;
        }
        killer[static_cast<std::size_t>(k + i - 1)].key = 2 * i;
    }
    for (int i = 0; i < n; ++i)
        killer[static_cast<std::size_t>(i)].id = i;
    std::vector<Elem> reference = killer;
    stlport::sort(killer.begin(), killer.end(), &less);
    Reference sorter(reference);
    sorter.sort();
    EXPECT_TRUE(sorter.usedHeapsort);
    expectSamePermutation(killer, reference);
    EXPECT_TRUE(std::is_sorted(killer.begin(), killer.end(), &less));
}

// STLport's sort is not stable: above the threshold equal elements change
// order; at or below it, the insertion sort keeps them.
TEST(StlSort, IsStableOnlyUpToSixteenElements) {
    std::vector<Elem> small(16);
    for (int i = 0; i < 16; ++i)
        small[static_cast<std::size_t>(i)] = {i % 2, i};
    stlport::sort(small.begin(), small.end(), &less);
    EXPECT_TRUE(std::is_sorted(small.begin(), small.end(), [](const Elem& a, const Elem& b) {
        return a.key != b.key ? a.key < b.key : a.id < b.id;
    }));
    std::vector<Elem> big(64);
    for (int i = 0; i < 64; ++i)
        big[static_cast<std::size_t>(i)] = {i % 2, i};
    stlport::sort(big.begin(), big.end(), &less);
    EXPECT_TRUE(std::is_sorted(big.begin(), big.end(), &less));
    EXPECT_FALSE(std::is_sorted(big.begin(), big.end(), [](const Elem& a, const Elem& b) {
        return a.key != b.key ? a.key < b.key : a.id < b.id;
    }));
}
