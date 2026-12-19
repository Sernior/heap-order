#pragma once
#include <algorithm>
#include <cassert>
#include <functional>
#include <iterator>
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

    constexpr explicit heap_order_iterator(Val& heap, Compare const& comp, Proj const& proj)
        : heap_begin_(std::ranges::begin(heap)), heap_end_(std::ranges::end(heap)),
          comp_(std::ref(comp)), proj_(std::ref(proj)) {
        if (heap_begin_ != heap_end_) {
            frontier_.push_back(0);
        }
    }

    constexpr heap_order_iterator(heap_order_iterator&&) = default;

    constexpr heap_order_iterator& operator=(heap_order_iterator&&) = default;

    heap_order_iterator(heap_order_iterator const&) = delete;

    heap_order_iterator& operator=(heap_order_iterator const&) = delete;

    constexpr std::ranges::range_reference_t<Val> operator*() const {
        return heap_begin_[frontier_.front()];
    }

    constexpr bool operator==(std::default_sentinel_t) const noexcept { return frontier_.empty(); }

    constexpr heap_order_iterator& operator++() {
        assert(!frontier_.empty() && "Incrementing past the end of the heap_order_iterator");
        difference_type current_index = frontier_.front();
        std::ranges::pop_heap(frontier_, comp_, projection());
        frontier_.pop_back();

        difference_type left_child_index = 2 * current_index + 1;
        difference_type right_child_index = 2 * current_index + 2;

        if (left_child_index < std::distance(heap_begin_, heap_end_))
            push(left_child_index);

        if (right_child_index < std::distance(heap_begin_, heap_end_))
            push(right_child_index);
        return *this;
    }

    constexpr void operator++(int) { ++(*this); }

private:
    iterator_type heap_begin_;
    iterator_type heap_end_;

    // In the future this could be generilized to a custom allocator, but for now we just use
    // std::vector.
    std::vector<difference_type> frontier_;

    std::reference_wrapper<Compare const> comp_;
    std::reference_wrapper<Proj const> proj_;

    constexpr void push(difference_type index) {
        frontier_.push_back(index);
        std::ranges::push_heap(frontier_, comp_, projection());
    }

    constexpr auto projection() const {
        return [this](difference_type index) -> decltype(auto) {
            return std::invoke(proj_, heap_begin_[index]);
        };
    }
};

} // namespace detail

template <std::ranges::view Val, typename Compare = std::ranges::less,
          typename Proj = std::identity>
requires std::ranges::random_access_range<Val const> &&
         std::indirect_strict_weak_order<Compare,
                                         std::projected<std::ranges::iterator_t<Val const>, Proj>>
class heap_order_view : public std::ranges::view_interface<heap_order_view<Val, Compare, Proj>> {
public:
    constexpr explicit heap_order_view(Val base, Compare comp = {}, Proj proj = {})
        : base_(std::move(base)), comp_(std::move(comp)), proj_(std::move(proj)) {}

    constexpr auto begin() const {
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
