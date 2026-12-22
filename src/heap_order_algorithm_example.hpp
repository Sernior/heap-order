/*
A simple implementation that shows the heap order algorithm. It is a reference, not meant to be
used.

Every element not taken yet is either in the frontier or below an element of the frontier, so the
largest element of the frontier is always the next one.

For the first k elements of a heap of n elements:
- Time: O(k log k), independent of n. At most 4 k log2(k + 1) comparisons.
  Measured on random heaps: about 1.2 to 1.4 k log2(k) (12,656 for k = 1000 and n = 10^5,
  12,666 for n = 10^7).
- Space: O(k). The frontier holds at most k + 1 indices and does not care about the size of the
  elements of the heap.

It only handles the default heap: a max-heap of int, as built by std::ranges::make_heap(h) with
std::ranges::less and std::identity. The view takes any comparator and projection.

In Debug builds the is_heap assertion adds O(n).
*/

#pragma once
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <queue>
#include <vector>
namespace heap_order::baseline {
using namespace std;

inline vector<int> returnkElements(vector<int> const& arr, ptrdiff_t k) {
    assert(k <= std::ssize(arr));
    assert(k > 0);
    assert(std::ssize(arr) > 0);
    assert(std::ranges::is_heap(arr));
    vector<int> result;
    auto lessByValue = [&](ptrdiff_t lhs, ptrdiff_t rhs) -> bool { return arr[lhs] < arr[rhs]; };
    priority_queue frontier(lessByValue, vector<ptrdiff_t>{0});
    auto inBound = [&](ptrdiff_t index) -> bool { return index < std::ssize(arr); };
    while (std::ssize(result) < k) {
        result.push_back(arr[frontier.top()]);
        ptrdiff_t const currentIndex = frontier.top();
        frontier.pop();
        ptrdiff_t const nextLeft = 2 * currentIndex + 1;
        ptrdiff_t const nextRight = 2 * currentIndex + 2;
        if (inBound(nextLeft) && inBound(nextRight)) {

            // this If will at best skip one final push to the frontier so can be removed for
            // simplicity.
            if (std::ssize(result) == k - 1) {
                ptrdiff_t const nextIndex = arr[nextLeft] > arr[nextRight] ? nextLeft : nextRight;
                frontier.push(nextIndex);
                continue;
            }
            frontier.push(nextLeft);
            frontier.push(nextRight);
        } else if (inBound(nextLeft)) {
            frontier.push(nextLeft);
        }
    }
    return result;
}
} // namespace heap_order::baseline
