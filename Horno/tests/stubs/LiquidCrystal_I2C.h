#pragma once
#include <stdint.h>
#include <stddef.h>
// LCD virtual para verificar posiciones y cantidad de escrituras.
class LiquidCrystal_I2C
{
public:
    inline static int row = 0, col = 0, writes = 0;
    inline static char cells[4][20]{};
    inline static uint8_t glyphs[8][8]{};
    inline static unsigned createCalls[8]{};
    inline static bool visible = false, blinking = false;
    LiquidCrystal_I2C(uint8_t, int, int) {}
    void init() {}
    void createChar(uint8_t location, uint8_t bitmap[])
    {
        ++createCalls[location & 7];
        for (int i = 0; i < 8; ++i)
            glyphs[location & 7][i] = bitmap[i];
    }
    void backlight() {}
    void clear() {}
    void setCursor(int c, int r) { col = c; row = r; }
    void cursor() { visible = true; }
    void noCursor() { visible = false; }
    void blink() { blinking = true; }
    void noBlink() { blinking = false; }
    size_t write(uint8_t ch) { if (row >= 0 && row < 4 && col >= 0 && col < 20) cells[row][col] = (char)ch; ++writes; ++col; return 1; }
};
