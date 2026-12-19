#pragma once
#include <cassert>
#include <functional>
#include <iterator>
#include <queue>
#include <ranges>
#include <utility>
#include <vector>

namespace heap_order {
namespace detail {

template <typename Val, typename Compare = std::ranges::less, typename Proj = std::identity>
requires std::ranges::random_access_range<Val> &&
         std::indirect_strict_weak_order<Compare,
                                         std::projected<std::ranges::iterator_t<Val>, Proj>>
class heap_order_iterator {

    using iterator_type = std::ranges::iterator_t<Val>;

public:
    using value_type = std::ranges::range_value_t<Val>;
    using difference_type = std::ranges::range_difference_t<Val>;
    using iterator_concept = std::input_iterator_tag;

    explicit heap_order_iterator(Val& heap, Compare comp = {}, Proj proj = {})
        : heap_begin_(std::ranges::begin(heap)), heap_end_(std::ranges::end(heap)),
          priority_queue_(IndexComparator{heap_begin_, comp, proj}) {
        if (heap_begin_ != heap_end_) {
            priority_queue_.push(0);
        }
    }

    heap_order_iterator(heap_order_iterator&&) = default;

    heap_order_iterator& operator=(heap_order_iterator&&) = default;

    heap_order_iterator(heap_order_iterator const&) = delete;

    heap_order_iterator& operator=(heap_order_iterator const&) = delete;

    std::ranges::range_reference_t<Val> operator*() const {
        return heap_begin_[priority_queue_.top()];
    }

    bool operator==(std::default_sentinel_t) const noexcept { return priority_queue_.empty(); }

    heap_order_iterator& operator++() {
        assert(!priority_queue_.empty() && "Incrementing past the end of the heap_order_iterator");
        difference_type current_index = priority_queue_.top();
        priority_queue_.pop();

        difference_type left_child_index = 2 * current_index + 1;
        difference_type right_child_index = 2 * current_index + 2;

        if (left_child_index < std::distance(heap_begin_, heap_end_))
            priority_queue_.push(left_child_index);

        if (right_child_index < std::distance(heap_begin_, heap_end_))
            priority_queue_.push(right_child_index);
        return *this;
    }

    void operator++(int) { ++(*this); }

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

} // namespace detail

template <std::ranges::view Val, typename Compare = std::ranges::less,
          typename Proj = std::identity>
requires std::ranges::random_access_range<Val const> &&
         std::indirect_strict_weak_order<Compare,
                                         std::projected<std::ranges::iterator_t<Val const>, Proj>>
class heap_order_view : public std::ranges::view_interface<heap_order_view<Val, Compare, Proj>> {
public:
    explicit heap_order_view(Val base, Compare comp = {}, Proj proj = {})
        : base_(std::move(base)), comp_(std::move(comp)), proj_(std::move(proj)) {}

    auto begin() const {
        return detail::heap_order_iterator<Val const, Compare, Proj>(base_, comp_, proj_);
    }

    constexpr std::default_sentinel_t end() const noexcept { return std::default_sentinel; }

private:
    Val base_;
    Compare comp_;
    Proj proj_;
};

template <typename Val, typename Compare = std::ranges::less, typename Proj = std::identity>
heap_order_view(Val&&, Compare = {}, Proj = {})
    -> heap_order_view<std::views::all_t<Val>, Compare, Proj>;

namespace detail {
template <typename Compare = std::ranges::less, typename Proj = std::identity>
struct heap_order_closure
    : public std::ranges::range_adaptor_closure<heap_order_closure<Compare, Proj>> {
    Compare comp_;
    Proj proj_;

    constexpr heap_order_closure(Compare comp = {}, Proj proj = {})
        : comp_(std::move(comp)), proj_(std::move(proj)) {}

    template <std::ranges::viewable_range R>
    constexpr auto operator()(R&& r) const {
        return heap_order_view<std::views::all_t<R>, Compare, Proj>(std::forward<R>(r), comp_,
                                                                    proj_);
    }
};

struct heap_order_fn : std::ranges::range_adaptor_closure<heap_order_fn> {
    template <std::ranges::viewable_range R, typename Compare = std::ranges::less,
              typename Proj = std::identity>
    constexpr auto operator()(R&& r, Compare comp = {}, Proj proj = {}) const {
        return heap_order_view<std::views::all_t<R>, Compare, Proj>(std::forward<R>(r), comp, proj);
    }

    // heap_order(comp, proj)
    template <typename Compare, typename Proj = std::identity>
    requires(!std::ranges::range<Compare>)
    constexpr auto operator()(Compare comp, Proj proj = {}) const {
        return heap_order_closure<Compare, Proj>(comp, proj);
    }
};

} // namespace detail

namespace views {
inline constexpr detail::heap_order_fn heap_order{};

} // namespace views

} // namespace heap_order
