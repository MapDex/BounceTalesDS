#pragma once
#include <stdint.h>

// Fast integer square root (floor) using restoring bit algorithm with a leading-bit skip.
static inline uint32_t fastIsqrt32(uint32_t x) {
    if (x == 0) return 0;
    uint32_t res = 0;
    uint32_t bit = 1u << ((31 - __builtin_clz(x)) & ~1);
    while (bit != 0) {
        if (x >= res + bit) { x -= res + bit; res = (res >> 1) + bit; }
        else res >>= 1;
        bit >>= 2;
    }
    return res;
}

static inline uint64_t fastIsqrt64(uint64_t x) {
    if (x <= 0xFFFFFFFFull) return fastIsqrt32((uint32_t)x);
    uint64_t res = 0;
    uint64_t bit = 1ULL << ((63 - __builtin_clzll(x)) & ~1);
    while (bit != 0) {
        if (x >= res + bit) { x -= res + bit; res = (res >> 1) + bit; }
        else res >>= 1;
        bit >>= 2;
    }
    return res;
}

// Fast float square root using the Quake inverse-sqrt seed + two Newton iterations.
static inline float fastSqrtF(float x) {
    if (x <= 0.0f) return 0.0f;
    union { float f; uint32_t u; } v;
    v.f = x;
    v.u = 0x5f3759dfu - (v.u >> 1);
    float y = v.f;
    float halfx = 0.5f * x;
    y = y * (1.5f - halfx * y * y);
    y = y * (1.5f - halfx * y * y);
    return x * y;
}
