A few considerations that come to mind at first glance and seem reasonable.
Let `h` be a heap of n elements:
1. heap_order is lazy, so if we write `h | heap_order | take(k)`, both the time and the space complexity
   must depend only on k.
2. heap_order must take the same arguments as the other heap algorithms, that is, a comparator and a
   projection, because heap_order cannot know what kind of heap `h` is.
3. heap_order must not modify `h`.
