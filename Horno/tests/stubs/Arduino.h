#pragma once
#include <stdint.h>
#include <stddef.h>
#include <algorithm>
extern uint32_t fakeMillis;
inline uint32_t millis() { return fakeMillis; }
template <typename T> T constrain(T v, T lo, T hi)
{
    return std::min(std::max(v, lo), hi);
}
