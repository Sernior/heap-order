#pragma once
#include <cstddef>
#include <functional>
#include <iterator>
#include <queue>
#include <ranges>
#include <vector>

namespace heap_order {

template <typename Val, typename Compare = std::ranges::less, typename Proj = std::identity>
requires std::ranges::random_access_range<Val> &&
         std::indirect_strict_weak_order<Compare,
                                         std::projected<std::ranges::iterator_t<Val>, Proj>>
class heap_order_iterator {

    using iterator_type = std::ranges::iterator_t<Val>;

public:
    using value_type = std::ranges::range_value_t<Val>;
    using difference_type = std::ranges::range_difference_t<Val>;

    explicit heap_order_iterator(Val& heap, Compare comp = {}, Proj proj = {})
        : heap_begin_(std::ranges::begin(heap)), heap_end_(std::ranges::end(heap)),
          priority_queue_(IndexComparator{heap_begin_, comp, proj}) {
        if (heap_begin_ != heap_end_) {
            priority_queue_.push(0);
        }
    }

private:
    iterator_type heap_begin_;
    iterator_type heap_end_;

        // The priority queue holds indices into the heap, not the values themselves.
        // So we need a comparator that compares the values at those indices in the heap.
    struct IndexComparator {
        iterator_type heap_begin_;
        Compare comp_;
        Proj proj_;

        bool operator()(difference_type lhs, difference_type rhs) const {
            return std::invoke(comp_, std::invoke(proj_, heap_begin_[lhs]),
                               std::invoke(proj_, heap_begin_[rhs]));
        }
    };

        // vector should be replaced with a custom allocator in the future.
    std::priority_queue<difference_type, std::vector<difference_type>, IndexComparator>
        priority_queue_;
};

class heap_order_view {
public:
    constexpr std::default_sentinel_t end() const noexcept { return std::default_sentinel; }

private:
};
} // namespace heap_order
