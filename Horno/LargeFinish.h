#pragma once
#include <stdint.h>  // Biblioteca estandar C++
#include <string.h>  // Biblioteca estandar C++

// Reutiliza los segmentos de temperatura. Solo N necesita la diagonal CGRAM 7.
namespace largeFinish
{
constexpr uint8_t DIAGONAL[8] = {24, 24, 12, 12, 6, 6, 3, 3};
constexpr uint8_t LETTERS[2][12] = {
    {2, 5, 5, ' ', 3, 2, 3, ' ', 2, 7, ' ', 2},
    {2, ' ', ' ', ' ', 4, 2, 4, ' ', 2, ' ', 7, 2}
};

inline void draw(char (&rows)[4][21])
{
    for (auto& row : rows)
        memset(row, ' ', 20);
    for (unsigned y = 0; y < 2; ++y)
        for (unsigned x = 0; x < 12; ++x)
            rows[y + 1][x + 4] = (char)LETTERS[y][x];
}
}  // namespace largeFinish
