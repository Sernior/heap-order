// Time to visit the k largest elements of a heap of n elements in order: heap_order against what
// can be written today with the standard library. Prints Markdown tables, in microseconds
// (medians).
//
// Every way visits the same elements in the same order, which is checked before measuring. The time
// includes the memory that each way allocates. Build in Release mode (preset "benchmark-gcc" or
// "benchmark-clang").
#include "heap_order.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <random>
#include <ranges>
#include <ratio>
#include <string>
#include <utility>
#include <vector>

namespace {

// ---- The ways to visit the first k elements ---------------------------------------------------

struct use_heap_order {
    static constexpr char const* name = "heap_order";

    template <class T>
    void operator()(std::vector<T>& heap, std::ptrdiff_t k, auto visit) const {
        for (T const& x : std::as_const(heap) | hop::views::heap_order | std::views::take(k))
            visit(x);
    }
};

// Not a fair replacement, because it modifies the heap: the elements are the same at the end, but
// their positions are not.
struct pop_and_push_back {
    static constexpr char const* name = "pop, then push back (modifies)";

    template <class T>
    void operator()(std::vector<T>& heap, std::ptrdiff_t k, auto visit) const {
        auto const end = heap.end();
        for (auto last = end; last != end - k; --last) {
            std::ranges::pop_heap(heap.begin(), last);
            visit(std::as_const(*std::prev(last)));
        }
        for (auto last = end - k; last != end;)
            std::ranges::push_heap(heap.begin(), ++last);
    }
};

struct copy_and_pop_heap {
    static constexpr char const* name = "copy + pop_heap";

    template <class T>
    void operator()(std::vector<T>& heap, std::ptrdiff_t k, auto visit) const {
        std::vector<T> copy = heap;
        for (; k > 0; --k) {
            std::ranges::pop_heap(copy);
            visit(std::as_const(copy.back()));
            copy.pop_back();
        }
    }
};

struct copy_and_nth_element {
    static constexpr char const* name = "copy + nth_element + sort";

    template <class T>
    void operator()(std::vector<T>& heap, std::ptrdiff_t k, auto visit) const {
        std::vector<T> copy = heap;
        auto const kth = copy.begin() + k;
        std::ranges::nth_element(copy, kth, std::ranges::greater{});
        std::ranges::sort(copy.begin(), kth, std::ranges::greater{});
        for (T const& x : std::ranges::subrange(copy.begin(), kth))
            visit(x);
    }
};

struct copy_and_partial_sort {
    static constexpr char const* name = "copy + partial_sort";

    template <class T>
    void operator()(std::vector<T>& heap, std::ptrdiff_t k, auto visit) const {
        std::vector<T> copy = heap;
        auto const kth = copy.begin() + k;
        std::ranges::partial_sort(copy, kth, std::ranges::greater{});
        for (T const& x : std::ranges::subrange(copy.begin(), kth))
            visit(x);
    }
};

struct partial_sort_copy {
    static constexpr char const* name = "partial_sort_copy";

    template <class T>
    void operator()(std::vector<T>& heap, std::ptrdiff_t k, auto visit) const {
        std::vector<T> largest(static_cast<std::size_t>(k));
        std::ranges::partial_sort_copy(heap, largest, std::ranges::greater{});
        for (T const& x : largest)
            visit(x);
    }
};

// Like heap_order, it does not copy the elements.
struct partial_sort_copy_of_pointers {
    static constexpr char const* name = "partial_sort_copy of pointers";

    template <class T>
    void operator()(std::vector<T>& heap, std::ptrdiff_t k, auto visit) const {
        std::vector<T const*> largest(static_cast<std::size_t>(k));
        auto const value = [](T const* p) -> T const& { return *p; };
        std::ranges::partial_sort_copy(heap | std::views::transform([](T const& x) { return &x; }),
                                       largest, std::ranges::greater{}, value, value);
        for (T const* const p : largest)
            visit(*p);
    }
};

// ---- Measuring --------------------------------------------------------------------------------

// Written with the visited elements, so that the compiler cannot remove the work.
std::uint64_t volatile result;

std::uint64_t digest(int x) { return static_cast<std::uint64_t>(x); }
std::uint64_t digest(std::string const& x) { return static_cast<unsigned char>(x.back()); }

template <class T>
void run(auto way, std::vector<T>& heap, std::ptrdiff_t k) {
    std::uint64_t sum = 0;
    way(heap, k, [&sum](T const& x) { sum += digest(x); });
    result = sum;
}

template <class T>
void check(auto way, std::vector<T> heap, std::ptrdiff_t k) {
    std::vector<T> expected = heap;
    std::ranges::sort(expected, std::ranges::greater{});
    expected.resize(static_cast<std::size_t>(k));

    std::vector<T> visited;
    way(heap, k, [&visited](T const& x) { visited.push_back(x); });
    if (visited != expected || !std::ranges::is_heap(heap)) {
        std::fprintf(stderr, "wrong result: %s\n", way.name);
        std::exit(EXIT_FAILURE);
    }
}

// Median time of one run, in microseconds. Short runs are measured in groups, because reading the
// clock takes about as long as they do.
template <class T>
double median_time(auto way, std::vector<T>& heap, std::ptrdiff_t k) {
    using clock = std::chrono::steady_clock;
    using microseconds = std::chrono::duration<double, std::micro>;
    auto const time_of = [&](std::int64_t runs) {
        auto const start = clock::now();
        for (std::int64_t i = 0; i < runs; ++i)
            run(way, heap, k);
        return microseconds(clock::now() - start).count();
    };

    std::int64_t group = 1;
    while (time_of(group) < 50)
        group *= 2;

    std::vector<double> times;
    auto const start = clock::now();
    while (times.size() < 7 || clock::now() - start < std::chrono::milliseconds(50))
        times.push_back(time_of(group) / static_cast<double>(group));
    auto const middle = times.begin() + std::ssize(times) / 2;
    std::ranges::nth_element(times, middle);
    return *middle;
}

template <class T, class... Ways>
void table(char const* title, auto make_element, std::vector<std::ptrdiff_t> const& sizes) {
    std::printf("\n### %s\n\n| n | k |", title);
    (std::printf(" %s |", Ways::name), ...);
    std::printf("\n|---:|---:|");
    ((static_cast<void>(Ways{}), std::printf("---:|")), ...);
    std::printf("\n");

    for (std::ptrdiff_t const n : sizes) {
        std::vector<T> heap;
        heap.reserve(static_cast<std::size_t>(n));
        for (std::ptrdiff_t i = 0; i < n; ++i)
            heap.push_back(make_element());
        std::ranges::make_heap(heap);

        // k = n (a complete sort) only where it does not take too long.
        for (std::ptrdiff_t k = 1; k <= std::min<std::ptrdiff_t>(n, 100'000); k *= 10) {
            if (n <= 100'000)
                (check(Ways{}, heap, k), ...);
            std::printf("| %td | %td |", n, k);
            // Each way gets the heap as make_heap built it.
            (
                [&] {
                    std::vector<T> input = heap;
                    std::printf(" %.3f |", median_time(Ways{}, input, k));
                    std::fflush(stdout);
                }(),
                ...);
            std::printf("\n");
        }
    }
}

template <class T>
void table_of_all_ways(char const* title, auto make_element,
                       std::vector<std::ptrdiff_t> const& sizes) {
    table<T, use_heap_order, copy_and_pop_heap, copy_and_partial_sort, copy_and_nth_element,
          partial_sort_copy, partial_sort_copy_of_pointers, pop_and_push_back>(title, make_element,
                                                                               sizes);
}

} // namespace

int main() {
#ifndef NDEBUG
    std::fprintf(stderr, "Warning: assertions are active. Build in Release mode.\n");
#endif
    std::mt19937 rng(42);

    table_of_all_ways<int>("int", [&rng] { return static_cast<int>(rng() >> 1); },
                           {1'000, 100'000, 10'000'000});

    // Too long for the small string optimization.
    auto const make_string = [&rng] {
        std::string s(40, ' ');
        for (char& c : s)
            c = static_cast<char>('a' + rng() % 26);
        return s;
    };
    table_of_all_ways<std::string>("std::string of 40 characters", make_string,
                                   {1'000, 100'000, 1'000'000});
}
