#include "heap_order_algorithm_example.hpp"

#include "check.hpp"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <functional>
#include <random>
#include <vector>

using ints = std::vector<int>;
using algorithm = ints (*)(ints const&, std::ptrdiff_t);

void known_heaps(algorithm returnkElements) {
    ints const h{50, 40, 45, 20, 38, 44, 30, 10, 15, 35, 12, 25, 43, 28, 5};
    CHECK(returnkElements(h, 1) == ints{50});
    // 40 waits in the frontier while the right subtree is visited.
    CHECK(returnkElements(h, 5) == ints{50, 45, 44, 43, 40});
    CHECK(returnkElements(h, 15) ==
          ints{50, 45, 44, 43, 40, 38, 35, 30, 28, 25, 20, 15, 12, 10, 5});

    // The smaller sibling (8) comes before the children of the larger one (1, 2).
    CHECK(returnkElements({10, 9, 8, 1, 2}, 3) == ints{10, 9, 8});
    CHECK(returnkElements({23, 18, 3, 15, 6}, 4) == ints{23, 18, 15, 6});
}

void edge_cases(algorithm returnkElements) {
    CHECK(returnkElements({7}, 1) == ints{7});
    CHECK(returnkElements({9, 8}, 2) == ints{9, 8});
    // The last element has only a left child.
    CHECK(returnkElements({9, 8, 7, 6}, 4) == ints{9, 8, 7, 6});
    CHECK(returnkElements({5, 5, 5, 5}, 4) == ints{5, 5, 5, 5});
    CHECK(returnkElements({INT_MAX, 0, INT_MIN}, 3) == ints{INT_MAX, 0, INT_MIN});
}

// The first k elements must be the k largest, in descending order.
void random_heaps(algorithm returnkElements) {
    std::mt19937 rng(1);
    for (int t = 0; t < 20000; ++t) {
        ints h(1 + rng() % 60);
        for (int& x : h)
            x = static_cast<int>(rng() % 41) - 20;  // few values: many duplicates
        std::ranges::make_heap(h);
        auto const k = static_cast<std::ptrdiff_t>(1 + rng() % h.size());

        ints expected = h;
        std::ranges::sort(expected, std::ranges::greater{});
        expected.resize(static_cast<std::size_t>(k));
        CHECK(returnkElements(h, k) == expected);
    }
}

void test(algorithm returnkElements) {
    known_heaps(returnkElements);
    edge_cases(returnkElements);
    random_heaps(returnkElements);
}

int main() {
    test(hop::baseline::returnkElements);
    test(hop::baseline::returnkElements_optimized);
}
