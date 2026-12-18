// The header must survive being included twice in a file, and in several files of one program.
// clang-format would remove the second include.
// NOLINTBEGIN(misc-include-cleaner)
// clang-format off
#include "heap_order_algorithm_example.hpp"
#include "heap_order_algorithm_example.hpp"
// clang-format on
// NOLINTEND(misc-include-cleaner)
