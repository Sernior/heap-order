// Tests of the view. The comments Dn refer to the design decisions.
#include "heap_order.hpp"

#include "check.hpp"
#include "heap_order_algorithm_example.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <deque>
#include <functional>
#include <iterator>
#include <list>
#include <numeric>
#include <queue>
#include <random>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

using heap_order::baseline::returnkElements;
namespace hv = heap_order::views;
using ints = std::vector<int>;

// ---- What the types must satisfy -------------------------------------------------------------

using view_t = decltype(std::declval<ints&>() | hv::heap_order);
using iterator_t = std::ranges::iterator_t<view_t>;

static_assert(std::ranges::view<view_t>);
static_assert(std::ranges::input_range<view_t>);
static_assert(!std::ranges::forward_range<view_t>);   // D7: input only
static_assert(!std::ranges::borrowed_range<view_t>);  // the iterator refers to the view
static_assert(std::copyable<view_t>);                 // D7: the view does not own the frontier
static_assert(std::ranges::input_range<view_t const>);  // D7: const-iterable
static_assert(std::movable<iterator_t>);
static_assert(!std::copyable<iterator_t>);  // D7: copying it would copy the frontier

// As small as the standard views: a comparator or a projection with no state takes no space (the
// recommended practice of [range.move.wrap], and [[no_unique_address]], which GCC and Clang honor).
static_assert(sizeof(view_t) == sizeof(std::ranges::ref_view<ints>));
inline constexpr auto less_than_pivot = [pivot = 0](int a, int b) { return a - pivot < b - pivot; };
inline constexpr auto minus_pivot = [pivot = 0](int x) { return x - pivot; };
static_assert(sizeof(decltype(std::declval<ints&>() | hv::heap_order(less_than_pivot))) ==
              sizeof(decltype(std::declval<ints&>() | std::views::transform(minus_pivot))));

// D8: the reference type is that of the underlying range.
static_assert(std::same_as<std::ranges::range_reference_t<view_t>, int&>);
static_assert(
    std::same_as<
        std::ranges::range_reference_t<decltype(std::declval<ints const&>() | hv::heap_order)>,
        int const&>);

// The same when the view owns the range: const only if the view is const.
using owning_t = decltype(std::declval<ints>() | hv::heap_order);
static_assert(std::same_as<std::ranges::range_reference_t<owning_t>, int&>);
static_assert(std::same_as<std::ranges::range_reference_t<owning_t const>, int const&>);

// A range that cannot be a heap is rejected, and the answer is "no", not a compilation error.
template <class R>
concept accepts_heap_order = requires(R&& r) { std::forward<R>(r) | hv::heap_order; };

static_assert(accepts_heap_order<ints&>);
static_assert(!accepts_heap_order<std::list<int>&>); // not random access
struct not_ordered {
    int x;
};
static_assert(!accepts_heap_order<std::vector<not_ordered>&>);
static_assert(!accepts_heap_order<decltype(std::views::iota(0))>); // no end

// As the standard views: default constructible when the parts are.
static_assert(std::default_initializable<heap_order::heap_order_view<std::views::all_t<ints>>>);
static_assert(!std::default_initializable<heap_order::heap_order_view<std::views::all_t<ints&>>>);

// ---- Behaviour -------------------------------------------------------------------------------

template <class R>
ints collect(R&& r) {
    ints out;
    for (int const x : r)
        out.push_back(x);
    return out;
}

ints random_ints(std::mt19937& rng, std::size_t n) {
    ints v(n);
    for (int& x : v)
        x = static_cast<int>(rng() % 41) - 20;
    return v;
}

void random_heaps() {
    std::mt19937 rng(2);
    for (int t = 0; t < 20000; ++t) {
        ints h = random_ints(rng, 1 + rng() % 60);
        std::ranges::make_heap(h);
        ints const before = h;
        auto const k = static_cast<std::ptrdiff_t>(1 + rng() % h.size());

        CHECK(collect(h | hv::heap_order | std::views::take(k)) == returnkElements(h, k));

        ints sorted = h;
        std::ranges::sort(sorted, std::ranges::greater{});
        CHECK(collect(h | hv::heap_order) == sorted);
        CHECK(h == before); // the heap is not modified

        std::ranges::make_heap(h, std::ranges::greater{});
        std::ranges::sort(sorted);
        CHECK(collect(h | hv::heap_order(std::ranges::greater{})) == sorted);
    }
}

void small_ranges() {
    ints empty;
    CHECK(collect(empty | hv::heap_order).empty());
    ints one{7};
    CHECK(collect(one | hv::heap_order) == ints{7});
    CHECK(collect(one | hv::heap_order | std::views::take(5)) == ints{7});
}

struct task {
    int priority;
    std::string note;
};

// Same comparator and projection as make_heap. D8: data outside the key can be modified.
void projection() {
    std::vector<task> tasks{{3, ""}, {5, ""}, {1, ""}, {4, ""}, {2, ""}};
    std::ranges::make_heap(tasks, std::ranges::less{}, &task::priority);

    ints priorities;
    for (task const& t : tasks | hv::heap_order(std::ranges::less{}, &task::priority))
        priorities.push_back(t.priority);
    CHECK(priorities == ints{5, 4, 3, 2, 1});

    for (task& t :
         tasks | hv::heap_order(std::ranges::less{}, &task::priority) | std::views::take(2))
        t.note = "next";
    for (task const& t : tasks)
        CHECK((t.note == "next") == (t.priority >= 4));
}

void iterating_again() {
    ints h{9, 7, 8, 3, 5, 6, 1};
    ints const sorted{9, 8, 7, 6, 5, 3, 1};

    auto v = h | hv::heap_order;
    CHECK(collect(v) == sorted);
    CHECK(collect(v) == sorted); // D7: every begin() starts from the root

    auto const cv = v;
    CHECK(collect(cv) == sorted);

    auto first = v.begin();
    auto second = v.begin();
    ++first;
    CHECK(*first == 8 && *second == 9); // independent iterators
}

// A lambda with captures is not assignable, but the view still has to be.
void comparator_with_captures(int const pivot) {
    auto closest_to_pivot = [pivot](int a, int b) {
        return std::abs(a - pivot) > std::abs(b - pivot);
    };
    static_assert(!std::movable<decltype(closest_to_pivot)>);

    ints h{1, 9, 5, 6, 3};
    std::ranges::make_heap(h, closest_to_pivot);
    auto v = h | hv::heap_order(closest_to_pivot);
    static_assert(std::ranges::view<decltype(v)>);
    CHECK(collect(v | std::views::take(3)) == ints{5, 6, 3});

    auto other = h | hv::heap_order(closest_to_pivot);
    v = other;
    CHECK(collect(v | std::views::take(1)) == ints{5});
}

// The comparator and the projection are called as const, as in std::views::take_while. If they
// cannot be, the answer is "no", not a compilation error.
template <class Compare, class Proj>
concept accepts_functions = requires(ints& h, Compare comp, Proj proj) {
    hv::heap_order(h, comp, proj);
    h | hv::heap_order(comp, proj);
};

struct mutable_less {
    int calls = 0;
    bool operator()(int a, int b) {
        ++calls;
        return a < b;
    }
};
struct mutable_identity {
    int calls = 0;
    int operator()(int x) {
        ++calls;
        return x;
    }
};
static_assert(accepts_functions<std::ranges::less, std::identity>);
static_assert(!accepts_functions<mutable_less, std::identity>);
static_assert(!accepts_functions<std::ranges::less, mutable_identity>);
static_assert(accepts_functions<std::reference_wrapper<mutable_less>, std::identity>);

// The user may also keep the comparator and pass a reference to it.
void comparator_by_reference() {
    ints const h{9, 7, 8, 3, 5};
    int calls = 0;
    auto counting_less = [&calls](int a, int b) {
        ++calls;
        return a < b;
    };
    CHECK(collect(h | hv::heap_order(std::ref(counting_less)) | std::views::take(3)) ==
          ints{9, 8, 7});
    CHECK(calls > 0);
}

struct copy_counting_less {
    int* copies;

    explicit copy_counting_less(int& counter) : copies(&counter) {}
    copy_counting_less(copy_counting_less const& other) : copies(other.copies) { ++*copies; }
    copy_counting_less(copy_counting_less&&) = default;
    copy_counting_less& operator=(copy_counting_less const&) = default;
    copy_counting_less& operator=(copy_counting_less&&) = default;
    ~copy_counting_less() = default;

    bool operator()(int a, int b) const { return a < b; }
};

// Iterating must not copy the comparator, which may be expensive to copy.
void comparator_is_not_copied() {
    ints h(1000);
    std::iota(h.rbegin(), h.rend(), 0);
    int copies = 0;
    auto v = h | hv::heap_order(copy_counting_less(copies));
    copies = 0;
    CHECK(std::ranges::distance(v) == 1000);
    CHECK(copies == 0);

    // Nor does creating the view from a temporary adaptor.
    copy_counting_less less(copies);
    auto w = h | hv::heap_order(std::move(less));
    CHECK(w.size() == 1000);
    CHECK(copies == 0);
}

// D3: the precondition applies from begin(), so the heap may change before it.
void heap_changed_before_begin() {
    ints h{9, 7, 8};
    auto v = h | hv::heap_order;
    h.push_back(10);
    std::ranges::push_heap(h);
    CHECK(collect(v) == ints{10, 9, 8, 7});
}

void composition() {
    ints const h{9, 7, 8, 3, 5, 6, 1};
    CHECK(collect(h | hv::heap_order | std::views::take_while([](int x) { return x >= 6; })) ==
          ints{9, 8, 7, 6});
    CHECK(collect(h | hv::heap_order | std::views::filter([](int x) { return x % 2 == 1; })) ==
          ints{9, 7, 5, 3, 1});
    CHECK(collect(ints{9, 7, 8, 3} | hv::heap_order) == ints{9, 8, 7, 3}); // owns a temporary
    CHECK((h | hv::heap_order | std::views::take(3) | std::ranges::to<std::vector>()) ==
          ints{9, 8, 7});
    CHECK(std::ranges::min(h | hv::heap_order | std::views::take(3)) == 7);
}

// The elements of the range may be temporaries, created each time they are read.
void elements_by_value() {
    ints const h{9, 7, 8, 3, 5};
    auto doubled = h | std::views::transform([](int x) { return 2 * x; });
    CHECK(collect(doubled | hv::heap_order) == ints{18, 16, 14, 10, 6});

    // Long enough to be allocated, so that AddressSanitizer sees a dangling reference.
    auto words = h | std::views::transform(
                         [](int x) { return std::string(40, static_cast<char>('a' + x)); });
    std::string initials;
    for (std::string const& word : words | hv::heap_order)
        initials += word.front();
    CHECK(initials == "jihfd");
}

void end_of_another_type() {
    auto r = std::views::iota(0, 5L) | std::views::transform([](int x) { return 10 - x; });
    static_assert(!std::ranges::common_range<decltype(r)>);
    CHECK(collect(r | hv::heap_order) == ints{10, 9, 8, 7, 6});
}

// As the standard views, heap_order accepts a range that can be iterated only if it is not const.
void range_not_const_iterable() {
    auto r = std::views::iota(0, 5L) | std::views::reverse;
    static_assert(!std::ranges::range<decltype(r) const>);
    auto v = r | hv::heap_order;
    static_assert(std::ranges::view<decltype(v)>);
    static_assert(!std::ranges::range<decltype(v) const>);
    CHECK(v.size() == 5);
    CHECK(collect(v) == ints{4, 3, 2, 1, 0});
    CHECK(collect(v | std::views::take(2)) == ints{4, 3});
}

void size_empty_and_base() {
    ints h{9, 7, 8};
    auto v = h | hv::heap_order;
    CHECK(v.size() == 3);
    CHECK(!v.empty());
    CHECK(&v.base().base() == &h);
    CHECK((ints{} | hv::heap_order).empty());
    CHECK((ints{9, 7, 8} | hv::heap_order).base().base() == ints{9, 7, 8}); // moves the heap out
}

// it.base() is the position of the element in the heap.
void position_in_the_heap() {
    ints h{9, 7, 8, 3, 5};
    auto v = h | hv::heap_order;
    std::vector<std::ptrdiff_t> positions;
    for (auto it = v.begin(); it != v.end(); ++it)
        positions.push_back(it.base() - h.begin());
    CHECK(positions == std::vector<std::ptrdiff_t>{0, 2, 1, 4, 3});
}

void comparator_and_projection_of_the_view() {
    ints const h{1, 2, 3};
    auto v = h | hv::heap_order(std::ranges::greater{}, std::negate{});
    CHECK(v.comp()(2, 1));
    CHECK(v.proj()(4) == -4);
}

// Elements that are tuples of references, kept in two containers.
void zipped_ranges() {
    ints priorities{9, 7, 8};
    std::vector<std::string> names{"a", "b", "c"};
    auto zipped = std::views::zip(priorities, names);
    auto v = zipped | hv::heap_order({}, [](auto const& e) { return std::get<0>(e); });
    static_assert(std::same_as<std::ranges::range_rvalue_reference_t<decltype(v)>,
                               std::ranges::range_rvalue_reference_t<decltype(zipped)>>);
    std::string out;
    for (auto&& [priority, name] : v)
        out += name;
    CHECK(out == "acb");
}

// As in std::ranges::sort(r, {}, projection).
void default_comparator_with_projection() {
    ints const h{1, 3, 2};
    CHECK(collect(h | hv::heap_order({}, std::negate{})) == ints{1, 2, 3});
    CHECK(collect(hv::heap_order(h, {}, std::negate{})) == ints{1, 2, 3});
}

// C arrays are ranges, as for the standard views. They must not be taken for a comparator, after
// decaying to a pointer. A function, or a pointer to one, is still a comparator.
bool greater_function(int lhs, int rhs) { return lhs > rhs; }

void c_arrays() {
    int heap[]{9, 7, 8, 3, 5};
    ints const sorted{9, 8, 7, 5, 3};
    CHECK(collect(heap | hv::heap_order) == sorted);
    CHECK(collect(hv::heap_order(heap)) == sorted);
    CHECK(collect(hv::heap_order(heap, std::ranges::less{})) == sorted);

    int min_heap[]{1, 3, 2};
    CHECK(collect(min_heap | hv::heap_order(greater_function)) == ints{1, 2, 3});
    CHECK(collect(min_heap | hv::heap_order(&greater_function)) == ints{1, 2, 3});
}

// Two adaptors can be joined before there is a heap.
void adaptor_composition() {
    auto const top3 = hv::heap_order | std::views::take(3);
    CHECK(collect(ints{9, 7, 8, 3, 5} | top3) == ints{9, 8, 7});
}

// The cost of the first k elements depends on k only, not on the size of the heap.
void cost_depends_on_k() {
    std::mt19937 rng(3);
    for (std::size_t const n : {std::size_t{1000}, std::size_t{1000000}}) {
        ints h(n);
        for (int& x : h)
            x = static_cast<int>(rng() >> 1);
        std::ranges::make_heap(h);
        for (int const k : {1, 10, 100}) {
            long comparisons = 0;
            auto counting_less = [&comparisons](int a, int b) {
                ++comparisons;
                return a < b;
            };
            int taken = 0;
            for ([[maybe_unused]] int const x :
                 h | hv::heap_order(counting_less) | std::views::take(k))
                ++taken;
            CHECK(taken == k);
            CHECK(static_cast<double>(comparisons) <= 4.0 * k * std::log2(k + 1.0));
        }
    }
}

// ---- std::priority_queue (D9, D10) ------------------------------------------------------------

using queue = std::priority_queue<int>;

template <class Q>
concept accepts_queue = requires(Q&& q) { hv::heap_order(std::forward<Q>(q)); };

static_assert(accepts_queue<queue&>);
static_assert(accepts_queue<queue const&>);
static_assert(accepts_queue<queue>);
static_assert(!accepts_queue<queue const>); // can be neither moved from nor referred to

template <class Q>
using queue_view_t = decltype(hv::heap_order(std::declval<Q>()));

static_assert(std::ranges::view<queue_view_t<queue&>>);
static_assert(std::ranges::view<queue_view_t<queue>>);
static_assert(std::copyable<queue_view_t<queue&>>);
static_assert(!std::copyable<queue_view_t<queue>>); // D10: owns the elements

// D9: the elements are const, as in top(), because modifying them could break the queue. When the
// view owns them there is no queue anymore, and they are those of any other range.
static_assert(std::same_as<std::ranges::range_reference_t<queue_view_t<queue&>>, int const&>);
static_assert(std::same_as<std::ranges::range_reference_t<queue_view_t<queue>>, int&>);

queue make_queue() {
    queue q;
    for (int const x : {3, 9, 5, 7, 8})
        q.push(x);
    return q;
}

void queue_by_reference() {
    queue q = make_queue();
    auto v = hv::heap_order(q);
    CHECK(collect(v | std::views::take(3)) == ints{9, 8, 7});
    CHECK(q.size() == 5 && q.top() == 9); // the queue is not modified
    CHECK(&*v.begin() == &q.top()); // and its elements are not copied

    q.push(10); // D3
    CHECK(collect(v) == ints{10, 9, 8, 7, 5, 3});

    queue const& cq = q;
    CHECK(collect(hv::heap_order(cq) | std::views::take(1)) == ints{10});
    CHECK(collect(hv::heap_order(queue{})).empty());
}

// D10: the view owns the container and the comparator.
void queue_by_value() {
    auto v = hv::heap_order(make_queue());
    CHECK(collect(v) == ints{9, 8, 7, 5, 3});
    CHECK(collect(std::move(v) | std::views::take(2)) == ints{9, 8});

    queue q = make_queue();
    CHECK(collect(hv::heap_order(std::move(q)) | std::views::take(2)) == ints{9, 8});
}

void queue_with_other_container_and_comparator() {
    std::priority_queue<int, std::deque<int>, std::greater<>> q;
    for (int const x : {3, 9, 5})
        q.push(x);
    CHECK(collect(hv::heap_order(q)) == ints{3, 5, 9});
    CHECK(collect(hv::heap_order(std::move(q))) == ints{3, 5, 9});
}

void queue_with_lambda_comparator() {
    auto closest_to_5 = [pivot = 5](int a, int b) {
        return std::abs(a - pivot) > std::abs(b - pivot);
    };
    std::priority_queue<int, ints, decltype(closest_to_5)> q(closest_to_5);
    for (int const x : {1, 9, 6, 3, 5})
        q.push(x);
    CHECK(collect(hv::heap_order(q) | std::views::take(3)) == ints{5, 6, 3});
    CHECK(collect(hv::heap_order(std::move(q)) | std::views::take(3)) == ints{5, 6, 3});
}

struct closest_to {
    int pivot;
    bool operator()(int a, int b) const { return std::abs(a - pivot) > std::abs(b - pivot); }
};

// Assigning to the queue replaces its comparator too, and the view must use the new one.
void queue_replaced_before_begin() {
    using closest_queue = std::priority_queue<int, ints, closest_to>;
    closest_queue q(closest_to{5}, ints{1, 9, 4, 7});
    closest_queue const other(closest_to{10}, ints{1, 9, 4, 7});
    auto v = hv::heap_order(q);
    CHECK(collect(v) == ints{4, 7, 1, 9} || collect(v) == ints{4, 7, 9, 1});
    q = other;
    CHECK(collect(v) == ints{9, 7, 4, 1});
}

struct move_only {
    int value;

    explicit move_only(int x) : value(x) {}
    move_only(move_only const&) = delete;
    move_only(move_only&&) = default;
    move_only& operator=(move_only const&) = delete;
    move_only& operator=(move_only&&) = default;
    ~move_only() = default;

    bool operator<(move_only const& other) const { return value < other.value; }
};

void queue_of_move_only_elements() {
    std::priority_queue<move_only> q;
    for (int const x : {3, 9, 5})
        q.emplace(x);
    move_only const* const top = &q.top();
    CHECK((*hv::heap_order(q).begin()).value == 9);

    auto v = hv::heap_order(std::move(q));
    CHECK(&*v.begin() == top); // the container is moved, not its elements
    ints values;
    for (move_only const& x : v)
        values.push_back(x.value);
    CHECK(values == ints{9, 5, 3});
}

// A class derived from std::priority_queue is a queue, not a comparator.
struct derived_queue : queue {
    using queue::queue;
};

static_assert(std::same_as<queue_view_t<derived_queue&>, queue_view_t<queue&>>);
static_assert(std::same_as<queue_view_t<derived_queue const&>, queue_view_t<queue const&>>);
static_assert(std::same_as<queue_view_t<derived_queue>, queue_view_t<queue>>);
static_assert(!accepts_queue<derived_queue const>);

void queue_of_derived_class() {
    derived_queue q(std::less<int>{}, ints{3, 9, 5});
    CHECK(collect(hv::heap_order(q)) == ints{9, 5, 3});
    CHECK(collect(hv::heap_order(std::move(q))) == ints{9, 5, 3});
}

// A queue that is also a range, as suggested on StackOverflow, must still use the comparator of the
// queue, not the default one of the overload for ranges. As it is a range, the pipe works too.
struct iterable_queue : std::priority_queue<int, ints, std::greater<>> {
    [[nodiscard]] auto begin() const { return c.begin(); }
    [[nodiscard]] auto end() const { return c.end(); }
};

void queue_that_is_also_a_range() {
    iterable_queue q;
    for (int const x : {5, 1, 4, 2, 3, 9, 0})
        q.push(x);
    static_assert(std::ranges::viewable_range<iterable_queue&>);
    ints const ascending{0, 1, 2, 3, 4, 5, 9};
    CHECK(collect(hv::heap_order(q)) == ascending);
    CHECK(collect(q | hv::heap_order) == ascending);
    CHECK(collect(hv::heap_order(std::move(q))) == ascending);
}

void random_queues() {
    std::mt19937 rng(4);
    for (int t = 0; t < 5000; ++t) {
        queue q;
        for (int const x : random_ints(rng, rng() % 60)) {
            q.push(x);
            if (rng() % 4 == 0)
                q.pop();
        }
        ints const visited = collect(hv::heap_order(q));
        ints popped;
        for (; !q.empty(); q.pop())
            popped.push_back(q.top());
        CHECK(visited == popped);
    }
}

// D5: usable in constant expressions.
constexpr std::array<int, 3> top3() {
    ints h{4, 9, 1, 7, 3, 8, 2};
    std::ranges::make_heap(h);
    std::array<int, 3> out{};
    std::size_t i = 0;
    for (int const x : h | hv::heap_order | std::views::take(3))
        out[i++] = x;
    return out;
}
static_assert(top3() == std::array{9, 8, 7});

int main() {
    random_heaps();
    small_ranges();
    projection();
    iterating_again();
    comparator_with_captures(5);
    comparator_by_reference();
    comparator_is_not_copied();
    adaptor_composition();
    c_arrays();
    elements_by_value();
    end_of_another_type();
    range_not_const_iterable();
    size_empty_and_base();
    default_comparator_with_projection();
    position_in_the_heap();
    comparator_and_projection_of_the_view();
    zipped_ranges();
    heap_changed_before_begin();
    composition();
    cost_depends_on_k();
    queue_by_reference();
    queue_by_value();
    queue_with_other_container_and_comparator();
    queue_with_lambda_comparator();
    queue_replaced_before_begin();
    queue_of_move_only_elements();
    queue_of_derived_class();
    queue_that_is_also_a_range();
    random_queues();
}
