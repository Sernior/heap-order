cmake_minimum_required(VERSION 3.25)
project(heap_order LANGUAGES CXX)

option(HEAP_ORDER_SANITIZE "Build the tests with AddressSanitizer and UBSan" OFF)
option(HEAP_ORDER_BENCHMARK "Build the benchmark" OFF)
option(HEAP_ORDER_CLANG_TIDY "Run clang-tidy (.clang-tidy) on the tests and the benchmark while building" OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default to Debug, so that the assertions in the headers are active.
get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT is_multi_config AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# The library is header-only.
add_library(heap_order INTERFACE)
target_include_directories(heap_order INTERFACE src)
target_compile_features(heap_order INTERFACE cxx_std_23)

if(HEAP_ORDER_CLANG_TIDY)
  find_program(HEAP_ORDER_CLANG_TIDY_EXE NAMES clang-tidy-22 clang-tidy REQUIRED)
endif()

enable_testing()

function(heap_order_add_test name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE heap_order)
  set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
  if(HEAP_ORDER_SANITIZE)
    target_compile_options(${name} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all)
    target_link_options(${name} PRIVATE -fsanitize=address,undefined)
  endif()
  if(HEAP_ORDER_CLANG_TIDY)
    set_target_properties(${name} PROPERTIES CXX_CLANG_TIDY ${HEAP_ORDER_CLANG_TIDY_EXE})
  endif()
  add_test(NAME ${name} COMMAND ${name})
endfunction()

heap_order_add_test(baseline_test tests/baseline_test.cpp tests/baseline_include_test.cpp)

heap_order_add_test(heap_order_test tests/heap_order_test.cpp)

# Not a test: run it by hand, in Release mode and with nothing else running.
if(HEAP_ORDER_BENCHMARK)
  add_executable(heap_order_benchmark benchmarks/heap_order_benchmark.cpp)
  target_link_libraries(heap_order_benchmark PRIVATE heap_order)
  set_target_properties(heap_order_benchmark PROPERTIES CXX_EXTENSIONS OFF)
  target_compile_options(heap_order_benchmark PRIVATE -Wall -Wextra -Wpedantic)
  if(HEAP_ORDER_CLANG_TIDY)
    set_target_properties(heap_order_benchmark PROPERTIES
      CXX_CLANG_TIDY ${HEAP_ORDER_CLANG_TIDY_EXE})
  endif()
endif()

# Targets "format" (rewrites the files) and "format-check" (only reports).
find_program(HEAP_ORDER_CLANG_FORMAT_EXE NAMES clang-format-22 clang-format)
if(HEAP_ORDER_CLANG_FORMAT_EXE)
  file(GLOB format_files CONFIGURE_DEPENDS src/*.hpp tests/*.hpp tests/*.cpp
    benchmarks/*.cpp)
  add_custom_target(format COMMAND ${HEAP_ORDER_CLANG_FORMAT_EXE} -i ${format_files} VERBATIM)
  add_custom_target(format-check
    COMMAND ${HEAP_ORDER_CLANG_FORMAT_EXE} --dry-run --Werror ${format_files} VERBATIM)
endif()
