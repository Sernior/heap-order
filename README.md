# heap_order

A lazy range adaptor that visits a heap in priority order without modifying it. It is the reference
implementation of a proposal for the C++ standard library, `std::views::heap_order`.

```cpp
std::vector<int> heap{3, 9, 5, 7, 8, 1, 4};
std::ranges::make_heap(heap);

for (int x : heap | hop::views::heap_order | std::views::take(3))
    std::print("{} ", x);  // 9 8 7, and heap is unchanged
```

Try it on Compiler Explorer: <https://godbolt.org/z/zefdvP5oh>

## Why

Today, to get the k largest elements of a heap of n elements you either modify the heap (`pop_heap`,
`partial_sort`, `nth_element`) or pay for all n elements (`partial_sort_copy`, or a copy of the heap).
`heap_order` does neither: the first k elements cost O(k log k) time and O(k) space, whatever the size of
the heap.

Design goals. Let `h` be a heap of n elements:

1. `heap_order` is lazy, so in `h | heap_order | take(k)` both the time and the space complexity depend only
   on k.
2. `heap_order` takes the same arguments as the other heap algorithms, a comparator and a projection,
   because it cannot know how `h` was built.
3. `heap_order` does not modify `h`.

## Usage

Header only, C++23. Copy [src/heap_order.hpp](src/heap_order.hpp) or add `src` to the include path. The
namespace is `hop` (heap order proposal).

```cpp
#include "heap_order.hpp"

h | hop::views::heap_order                        // a heap built with std::ranges::make_heap(h)
h | hop::views::heap_order(comp, proj)            // built with make_heap(h, comp, proj)
hop::views::heap_order(h, comp, proj)             // the same, in call form
hop::views::heap_order(queue)                     // a std::priority_queue, read without copying it
```

The range must be a heap when iteration starts, built with the same comparator and projection; otherwise the
behavior is undefined. Changing an element in a way that changes a comparison, or moving elements, makes the
existing iterators unusable.

## Performance

Median time in microseconds for the k largest of n `int` (GCC 15 `-O3`, Ryzen 5 7600X, December 2026,
[benchmarks/heap_order_benchmark.cpp](benchmarks/heap_order_benchmark.cpp)):

| n | k | `heap_order` | `pop_heap`, then `push_heap` back (modifies the heap) | copy + `partial_sort` | copy + `nth_element` + `sort` | `partial_sort_copy` | copy + `pop_heap` |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 100,000 | 10 | 0.10 | 0.40 | 25 | 47 | 18 | 5.7 |
| 100,000 | 1,000 | 21 | 37 | 43 | 52 | 37 | 35 |
| 100,000 | 10,000 | 465 | 371 | 290 | 466 | 270 | 327 |
| 10,000,000 | 10 | 0.10 | 0.59 | 17,482 | 37,125 | 1,910 | 16,141 |
| 10,000,000 | 1,000 | 21 | 57 | 18,076 | 36,740 | 1,919 | 17,017 |
| 10,000,000 | 100,000 | 10,764 | 5,781 | 24,422 | 40,454 | 6,969 | 60,098 |

For larger k, `partial_sort_copy` and `pop_heap` followed by `push_heap` are faster.

## Building the tests

Tested with GCC 14, GCC 15 and Clang 22 (libstdc++ and libc++).

```sh
cmake --preset gcc            # or gcc-14, clang-libcxx, clang-tidy
cmake --build --preset gcc
ctest --preset gcc
```

The benchmark has its own presets, `benchmark-gcc` and `benchmark-clang`, in Release mode.

## License

Apache License 2.0, see [LICENSE](LICENSE).
