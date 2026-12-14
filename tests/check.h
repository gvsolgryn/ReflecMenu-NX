#pragma once

#include <cmath>
#include <cstdio>

inline int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

#define CHECK_NEAR(a, b)                                                                      \
    do {                                                                                      \
        const double va_ = (a), vb_ = (b);                                                    \
        const double scale_ = std::fmax(1.0, std::fmax(std::fabs(va_), std::fabs(vb_)));      \
        if (std::fabs(va_ - vb_) > 1e-5 * scale_) {                                           \
            std::printf("%s:%d: CHECK_NEAR failed: %s = %f, %s = %f\n", __FILE__, __LINE__, #a, \
                        va_, #b, vb_);                                                        \
            ++g_failures;                                                                     \
        }                                                                                     \
    } while (0)

inline int Finish(const char* name)
{
    if (g_failures == 0) {
        std::printf("%s: all checks passed\n", name);
        return 0;
    }
    std::printf("%s: %d check(s) failed\n", name, g_failures);
    return 1;
}
