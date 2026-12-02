#pragma once
#include <cmath>  // C/C++ standard library
#include <stdint.h>  // C/C++ standard library
#include <stdio.h>  // C/C++ standard library
#include <string.h>  // C/C++ standard library

// Digitos de 3 columnas por 2 filas, construidos con cuatro segmentos reutilizables.
// Tecnica: https://forum.arduino.cc/t/large-alphanumeric-on-lcd/8946
// Patrones propios. CGRAM 1 queda reservado a WiFi y 0 nunca entra en las filas.
namespace largeTemperature
{
constexpr uint8_t FIRST_GLYPH = 2;
constexpr uint8_t GLYPHS[][8] = {
    {31, 31, 31, 31, 31, 31, 31, 31},  // 2: vertical completa
    {31, 31, 0, 0, 0, 0, 0, 0},        // 3: barra superior
    {0, 0, 0, 0, 0, 0, 31, 31},        // 4: barra inferior
    {31, 31, 0, 0, 0, 0, 31, 31},      // 5: superior y media
    {0, 0, 0, 0, 0, 0, 6, 6},          // 6: punto decimal
    {6, 9, 9, 6, 0, 0, 0, 0}           // 7: grados
};
constexpr uint8_t DIGITS[10][6] = {
    {2, 3, 2, 2, 4, 2},
    {' ', 2, ' ', ' ', 2, ' '},
    {5, 5, 2, 2, 4, 4},
    {5, 5, 2, 4, 4, 2},
    {2, 4, 2, ' ', ' ', 2},
    {2, 5, 5, 4, 4, 2},
    {2, 5, 5, 2, 4, 2},
    {3, 3, 2, ' ', ' ', 2},
    {2, 5, 2, 2, 4, 2},
    {2, 5, 2, 4, 4, 2}
};

// Solo dibuja las dos primeras filas. Devuelve false sin escribir ante dato invalido.
inline bool draw(float actual, char (&rows)[4][21])
{
    if (!std::isfinite(actual) || actual < -55 || actual > 125)
        return false;
    char text[12];
    snprintf(text, sizeof(text), "%.1f", actual);
    int width = -1;
    for (const char* c = text; *c; ++c)
        width += (*c == '.' ? 1 : 3) + 1;
    if (width > 17)
        return false;
    memset(rows[0], ' ', 20);
    memset(rows[1], ' ', 20);
    int col = (17 - width) / 2;
    for (const char* c = text; *c; ++c)
    {
        if (*c == '.')
        {
            rows[1][col] = 6;
            col += 2;
        }
        else
        {
            for (int i = 0; i < 3; ++i)
            {
                rows[0][col + i] = *c == '-' ? 4 : DIGITS[*c - '0'][i];
                rows[1][col + i] = *c == '-' ? ' ' : DIGITS[*c - '0'][i + 3];
            }
            col += 4;
        }
    }
    rows[0][18] = 7;
    rows[0][19] = 'C';
    return true;
}
}  // namespace largeTemperature
