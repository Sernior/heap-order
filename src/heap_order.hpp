// Complexity:
// - begin(): no comparisons and no projections.
// - The i-th increment: at most 4 log(i + 1) comparisons and twice as many projections.
// - The first k elements: O(k log k) time and O(k) space, independent of the size of the heap
//   and of the elements.
// - The frontier holds at most k indices (k + 1 when iterating through views::take(k)).

#pragma once
#include <algorithm>
#include <cassert>
#include <concepts>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <queue>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

namespace hop { // hop = heap order proposal
namespace detail {

template <typename R, typename Compare, typename Proj>
concept heap_range =
    std::ranges::random_access_range<R> && std::ranges::sized_range<R> &&
    std::indirect_strict_weak_order<Compare const,
                                    std::projected<std::ranges::iterator_t<R>, Proj const>>;

template <typename V>
concept simple_view = std::ranges::view<V> && std::ranges::range<V const> &&
                      std::same_as<std::ranges::iterator_t<V>, std::ranges::iterator_t<V const>> &&
                      std::same_as<std::ranges::sentinel_t<V>, std::ranges::sentinel_t<V const>>;

template <typename Val, typename Compare = std::ranges::less, typename Proj = std::identity>
requires heap_range<Val, Compare, Proj>
class heap_order_iterator {

    using iterator_type = std::ranges::iterator_t<Val>;

public:
    using value_type = std::ranges::range_value_t<Val>;
    using difference_type = std::ranges::range_difference_t<Val>;
    using iterator_concept = std::input_iterator_tag;

    constexpr explicit heap_order_iterator(Val& heap, Compare const& comp, Proj const& proj)
        : heap_begin_(std::ranges::begin(heap)), size_(std::ranges::distance(heap)), comp_(comp),
          proj_(proj) {
        if (size_ > 0) {
            frontier_.push_back(0);
        }
    }

    constexpr heap_order_iterator(heap_order_iterator&&) = default;

    constexpr heap_order_iterator& operator=(heap_order_iterator&&) = default;

    heap_order_iterator(heap_order_iterator const&) = delete;

    heap_order_iterator& operator=(heap_order_iterator const&) = delete;

    [[nodiscard]] constexpr std::ranges::range_reference_t<Val> operator*() const {
        return heap_begin_[frontier_.front()];
    }

    [[nodiscard]] constexpr bool operator==(std::default_sentinel_t) const noexcept {
        return frontier_.empty();
    }

    constexpr heap_order_iterator& operator++() {
        assert(!frontier_.empty() && "Incrementing past the end of the heap_order_iterator");
        difference_type const current_index = frontier_.front();
        std::ranges::pop_heap(frontier_, index_less());
        frontier_.pop_back();

        difference_type const left_child_index = 2 * current_index + 1;
        difference_type const right_child_index = 2 * current_index + 2;

        if (left_child_index < size_)
            push(left_child_index);

        if (right_child_index < size_)
            push(right_child_index);
        return *this;
    }

    constexpr void operator++(int) { ++(*this); }

    // The position of the current element in the heap.
    [[nodiscard]] constexpr iterator_type base() const {
        assert(!frontier_.empty() && "The end of heap_order has no position in the heap");
        return heap_begin_ + frontier_.front();
    }

    friend constexpr std::ranges::range_rvalue_reference_t<Val> iter_move(
        heap_order_iterator const& it) {
        return std::ranges::iter_move(it.base());
    }

private:
    iterator_type heap_begin_;
    difference_type size_;

    // In the future this could be generilized to a custom allocator, but for now we just use
    // std::vector (OPEN QUESTION).
    std::vector<difference_type> frontier_;

    std::reference_wrapper<Compare const> comp_;
    std::reference_wrapper<Proj const> proj_;

    constexpr void push(difference_type index) {
        frontier_.push_back(index);
        std::ranges::push_heap(frontier_, index_less());
    }

    [[nodiscard]] constexpr auto index_less() const {
        return [this](difference_type lhs, difference_type rhs) -> bool {
            return std::invoke(comp_, std::invoke(proj_, heap_begin_[lhs]),
                               std::invoke(proj_, heap_begin_[rhs]));
        };
    }
};

template <typename T>
class movable_box {
public:
    constexpr movable_box()
    requires std::default_initializable<T>
        : value_(std::in_place) {}
    constexpr explicit movable_box(T value) : value_(std::move(value)) {}
    movable_box(movable_box const&) = default;
    movable_box(movable_box&&) = default;
    constexpr movable_box& operator=(movable_box const& other) {
        if (this != std::addressof(other)) {
            value_.emplace(*other);
        }
        return *this;
    }
    constexpr movable_box& operator=(movable_box&& other) noexcept(
        std::is_nothrow_move_constructible_v<T>) {
        if (this != std::addressof(other)) {
            value_.emplace(std::move(*other.value_)); // NOLINT(bugprone-unchecked-optional-access)
        }
        return *this;
    }
    [[nodiscard]] constexpr T const& operator*() const {
        return *value_; // NOLINT(bugprone-unchecked-optional-access)
    }

private:
    std::optional<T> value_;
};

template <std::copyable T>
class movable_box<T> {
public:
    constexpr movable_box()
    requires std::default_initializable<T>
        : value_() {}
    constexpr explicit movable_box(T value) : value_(std::move(value)) {}
    [[nodiscard]] constexpr T const& operator*() const noexcept { return value_; }

private:
    [[no_unique_address]] T value_;
};

} // namespace detail

template <std::ranges::view Val, typename Compare = std::ranges::less,
          typename Proj = std::identity>
requires detail::heap_range<Val, Compare, Proj>
class heap_order_view : public std::ranges::view_interface<heap_order_view<Val, Compare, Proj>> {
public:
    heap_order_view()
    requires std::default_initializable<Val> && std::default_initializable<Compare> &&
                 std::default_initializable<Proj>
    = default;

    constexpr explicit heap_order_view(Val base, Compare comp = {}, Proj proj = {})
        : comp_(std::move(comp)), proj_(std::move(proj)), base_(std::move(base)) {}

    [[nodiscard]] constexpr auto begin()
    requires(!detail::simple_view<Val>)
    {
        return detail::heap_order_iterator<Val, Compare, Proj>(base_, *comp_, *proj_);
    }

    [[nodiscard]] constexpr auto begin() const
    requires detail::heap_range<Val const, Compare, Proj>
    {
        return detail::heap_order_iterator<Val const, Compare, Proj>(base_, *comp_, *proj_);
    }

    [[nodiscard]] constexpr std::default_sentinel_t end() const noexcept {
        return std::default_sentinel;
    }

    [[nodiscard]] constexpr auto size() { return std::ranges::size(base_); }
    [[nodiscard]] constexpr auto size() const
    requires std::ranges::sized_range<Val const>
    {
        return std::ranges::size(base_);
    }

    [[nodiscard]] constexpr Val base() const&
    requires std::copy_constructible<Val>
    {
        return base_;
    }
    [[nodiscard]] constexpr Val base() && { return std::move(base_); }

    [[nodiscard]] constexpr Compare const& comp() const { return *comp_; }
    [[nodiscard]] constexpr Proj const& proj() const { return *proj_; }

private:
    [[no_unique_address]] detail::movable_box<Compare> comp_;
    [[no_unique_address]] detail::movable_box<Proj> proj_;
    Val base_ = Val();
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
    [[nodiscard]] constexpr auto operator()(
        R&& r) const& -> heap_order_view<std::views::all_t<R>, Compare, Proj> {
        return heap_order_view<std::views::all_t<R>, Compare, Proj>(std::forward<R>(r), comp_,
                                                                    proj_);
    }

    template <std::ranges::viewable_range R>
    [[nodiscard]] constexpr auto operator()(
        R&& r) && -> heap_order_view<std::views::all_t<R>, Compare, Proj> {
        return heap_order_view<std::views::all_t<R>, Compare, Proj>(
            std::forward<R>(r), std::move(comp_), std::move(proj_));
    }
};

template <typename Q>
concept priority_queue_like = requires(Q const& q) {
    []<typename T, typename Container, typename Compare>(
        std::priority_queue<T, Container, Compare> const&) {}(q);
};

struct heap_order_fn : std::ranges::range_adaptor_closure<heap_order_fn> {
    template <std::ranges::viewable_range R, typename Compare = std::ranges::less,
              typename Proj = std::identity>
    requires(!priority_queue_like<R>)
    [[nodiscard]] constexpr auto operator()(R&& r, Compare comp = {}, Proj proj = {}) const
        -> heap_order_view<std::views::all_t<R>, Compare, Proj> {
        return heap_order_view<std::views::all_t<R>, Compare, Proj>(
            std::forward<R>(r), std::move(comp), std::move(proj));
    }

    // heap_order(comp, proj)
    template <typename Compare = std::ranges::less, typename Proj = std::identity>
    requires(!std::ranges::range<Compare> && !priority_queue_like<Compare>)
    [[nodiscard]] constexpr auto operator()(Compare&& comp, Proj&& proj = {}) const {
        return heap_order_closure<std::decay_t<Compare>, std::decay_t<Proj>>(
            std::forward<Compare>(comp), std::forward<Proj>(proj));
    }

    template <typename T, typename Container, typename Compare>
    struct queue_access : std::priority_queue<T, Container, Compare> {
        static constexpr auto& container(auto& queue) { return queue.*(&queue_access::c); }
        static constexpr auto& comparator(auto& queue) { return queue.*(&queue_access::comp); }
    };

    template <typename T, typename Container, typename Compare>
    [[nodiscard]] constexpr auto operator()(std::priority_queue<T, Container, Compare> const& q)
        const -> heap_order_view<std::ranges::ref_view<Container const>,
                                 std::reference_wrapper<Compare const>> {
        using access = queue_access<T, Container, Compare>;
        return heap_order_view<std::ranges::ref_view<Container const>,
                               std::reference_wrapper<Compare const>>(
            access::container(q), std::cref(access::comparator(q)));
    }

    template <typename T, typename Container, typename Compare>
    [[nodiscard]] constexpr auto operator()(std::priority_queue<T, Container, Compare>&& q) const
        -> heap_order_view<std::ranges::owning_view<Container>, Compare> {
        using access = queue_access<T, Container, Compare>;
        return heap_order_view<std::ranges::owning_view<Container>, Compare>(
            std::ranges::owning_view<Container>(std::move(access::container(q))),
            std::move(access::comparator(q)));
    }

    template <typename T, typename Container, typename Compare>
    constexpr auto operator()(std::priority_queue<T, Container, Compare> const&&) const = delete;
};

} // namespace detail

namespace views {
inline constexpr detail::heap_order_fn heap_order{};

} // namespace views

} // namespace hop
