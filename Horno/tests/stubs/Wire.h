#pragma once
#include <cstdint>
#include <vector>

struct FakeWire
{
    std::vector<uint8_t> bytes;
    unsigned transactions = 0;
    uint8_t address = 0, error = 0;
    void beginTransmission(uint8_t addr) { address = addr; bytes.clear(); }
    void write(uint8_t value) { bytes.push_back(value); }
    uint8_t endTransmission() { ++transactions; return error; }
};

inline FakeWire Wire;
