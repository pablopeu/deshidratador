#pragma once
#include <stdint.h>  // C/C++ standard library

// Eventos discretos completos; no interpretar la posicion parcial del encoder.
enum class InputEvent : uint8_t
{
    Right,
    Left,
    Tap
};

struct InputStats
{
    int a, b, sw;
    uint32_t right, left, taps, dropped, maxGapUs;
};

bool inputBegin();
bool inputRead(InputEvent& event);
void inputStats(InputStats& stats);
