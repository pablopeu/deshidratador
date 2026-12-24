#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// Doble del PCF8574 y de las operaciones HD44780 que usa Display.
struct FakeLcd
{
    inline static int row = 0, col = 0, writes = 0;
    inline static char cells[4][20]{};
    inline static uint8_t glyphs[8][8]{};
    inline static unsigned createCalls[8]{};
    inline static bool visible = false, blinking = false;

    bool fourBit = false, cgram = false;
    unsigned glyphOffset = 0;

    void transfer(const std::vector<uint8_t>& bytes)
    {
        if (bytes.size() == 3)
        {
            fourBit = (bytes[2] & 0xf0) == 0x20;
            return;
        }
        if (!fourBit)
            return;
        for (size_t i = 0; i + 5 < bytes.size(); i += 6)
        {
            const uint8_t value = (bytes[i + 2] & 0xf0) | (bytes[i + 5] >> 4);
            if (bytes[i + 2] & 1)
                data(value);
            else
                command(value);
        }
    }

    void data(uint8_t value)
    {
        if (cgram)
        {
            glyphs[(glyphOffset >> 3) & 7][glyphOffset & 7] = value;
            ++glyphOffset;
        }
        else
        {
            if (col < 20)
                cells[row][col] = static_cast<char>(value);
            ++col;
            ++writes;
        }
    }

    void command(uint8_t value)
    {
        if (value & 0x80)
        {
            constexpr int starts[] = {0x00, 0x40, 0x14, 0x54};
            cgram = false;
            const int location = value & 0x7f;
            for (int i = 0; i < 4; ++i)
            {
                if (location >= starts[i] && location < starts[i] + 20)
                {
                    row = i;
                    col = location - starts[i];
                    break;
                }
            }
        }
        else if (value & 0x40)
        {
            cgram = true;
            glyphOffset = value & 0x3f;
            ++createCalls[glyphOffset >> 3];
        }
        else if ((value & 0xf8) == 0x08)
        {
            visible = value & 2;
            blinking = value & 1;
        }
        else if (value == 0x01)
        {
            std::memset(cells, ' ', sizeof(cells));
            row = col = 0;
            cgram = false;
        }
    }
};

struct FakeWire
{
    std::vector<uint8_t> bytes;
    unsigned transactions = 0, failAt = 0;
    uint8_t address = 0, error = 0, failCommand = 0;
    FakeLcd lcd;

    void beginTransmission(uint8_t addr) { address = addr; bytes.clear(); }
    void write(uint8_t value) { bytes.push_back(value); }
    uint8_t endTransmission()
    {
        ++transactions;
        const bool matchesCommand = bytes.size() == 6 && !(bytes[2] & 1) &&
                                    ((bytes[2] & 0xf0) | (bytes[5] >> 4)) == failCommand;
        if (error && (failCommand ? matchesCommand : !failAt || transactions == failAt))
            return error;
        lcd.transfer(bytes);
        return 0;
    }
};

inline FakeWire Wire;
