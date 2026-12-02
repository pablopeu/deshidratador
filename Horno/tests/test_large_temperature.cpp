#include "../LargeTemperature.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>

int main()
{
    const uint8_t lowercase[] = {4, 4, 4, 2, 4, 4};
    assert(!memcmp(largeTemperature::CELSIUS, lowercase, sizeof(lowercase)));
    char rows[4][21];
    memset(rows, '.', sizeof(rows));
    for (auto& row : rows)
        row[20] = 0;
    for (float value : {-55.0f, -9.9f, -0.1f, 0.0f, 11.1f, 22.2f, 33.3f, 44.4f,
                        55.5f, 66.6f, 77.7f, 88.8f, 99.9f, 125.0f})
    {
        assert(largeTemperature::draw(value, rows));
        int right = 19;
        while (rows[0][right] == ' ')
            --right;
        for (int i = 0; i < 3; ++i)
        {
            assert(rows[0][right - 2 + i] == largeTemperature::CELSIUS[i]);
            assert(rows[1][right - 2 + i] == largeTemperature::CELSIUS[i + 3]);
        }
        int dots = 0;
        for (int r = 0; r < 2; ++r)
        {
            assert(rows[r][20] == 0);
            for (int col = 0; col < 20; ++col)
            {
                const auto c = (uint8_t)rows[r][col];
                assert(c == ' ' || (c >= 2 && c <= 6));
                dots += c == 6;
            }
        }
        assert(dots == 1 && rows[2][0] == '.' && rows[3][19] == '.');
    }
    for (float value : {-55.1f, 125.1f, std::numeric_limits<float>::quiet_NaN(),
                        std::numeric_limits<float>::infinity()})
    {
        char previous[4][21];
        memcpy(previous, rows, sizeof(rows));
        assert(!largeTemperature::draw(value, rows));
        assert(!memcmp(previous, rows, sizeof(rows)));
    }
    for (const auto& glyph : largeTemperature::GLYPHS)
        for (uint8_t pixelRow : glyph)
            assert(pixelRow <= 31);
    puts("PASS large temperature: all digits, decimal, signs, sensor range, invalid values and intact lower rows");
}
