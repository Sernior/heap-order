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
behavior is undefined. Modifying the heap during iteration is undefined behavior too.

## Performance

Median time in microseconds for the k largest of n `int` (GCC 15 `-O3`, Ryzen 5 7600X, December 2026,
[benchmarks/heap_order_benchmark.cpp](benchmarks/heap_order_benchmark.cpp)):

| n | k | `heap_order` | `partial_sort_copy` | copy + `pop_heap` | `pop_heap`, then `push_heap` back (modifies the heap) |
|---:|---:|---:|---:|---:|---:|
| 100,000 | 10 | 0.11 | 18 | 5.8 | 0.38 |
| 100,000 | 1,000 | 21 | 37 | 35 | 36 |
| 100,000 | 10,000 | 490 | 270 | 324 | 359 |
| 10,000,000 | 10 | 0.10 | 1,934 | 16,509 | 0.58 |
| 10,000,000 | 1,000 | 21 | 1,939 | 17,130 | 56 |
| 10,000,000 | 100,000 | 10,768 | 6,954 | 48,041 | 5,588 |

When k is a large part of n, sorting a copy is faster.

## Building the tests

Tested with GCC 14, GCC 15 and Clang 22 (libstdc++ and libc++).

```sh
cmake --preset gcc            # or clang-libcxx, clang-tidy
cmake --build --preset gcc
ctest --preset gcc
```

The benchmark has its own presets, `benchmark-gcc` and `benchmark-clang`, in Release mode.

## License

Apache License 2.0, see [LICENSE](LICENSE).
