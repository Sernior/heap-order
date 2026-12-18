// Minimal test support. Unlike assert, CHECK stays active in Release builds.
#pragma once
#include <cstdio>
#include <cstdlib>

#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #__VA_ARGS__);   \
            std::exit(EXIT_FAILURE);                                                               \
        }                                                                                          \
    } while (false)
