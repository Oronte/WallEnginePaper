#pragma once

// Tiny test framework (no dependency): each file exposes a Run...Tests() function called by
// TestMain.cpp; Check() prints [OK] / [FAIL] and counts the failures.
#include <cstdio>

namespace lwe::test {

inline int g_failures = 0;

inline void Check(bool condition, const char* what) {
    std::printf("[%s] %s\n", condition ? "OK" : "FAIL", what);
    if (!condition) {
        ++g_failures;
    }
}

inline void Section(const char* name) {
    std::printf("\n== %s ==\n", name);
}

}  // namespace lwe::test
