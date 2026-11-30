#pragma once
#include "ProgramTypes.h"
#include <stddef.h>  // Biblioteca estandar C++
#include <string.h>  // Biblioteca estandar C++

// Codificacion explicita little endian, sin padding ni dependencia de ABI.
inline void binaryPut(uint8_t* out, unsigned& offset, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        out[offset++] = (uint8_t)(value >> (8 * i));
}
inline uint32_t binaryGet(const uint8_t* in, unsigned& offset)
{
    uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i)
        value |= (uint32_t)in[offset++] << (8 * i);
    return value;
}
inline uint32_t binaryHash(const uint8_t* in, unsigned length)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < length; ++i)
        hash = (hash ^ in[i]) * 16777619u;
    return hash;
}
template <typename Storage, size_t Size>
bool verifiedBlob(Storage& storage, const char* key, const uint8_t (&bytes)[Size])
{
    uint8_t check[Size]{};
    return storage.putBytes(key, bytes, Size) == Size && storage.getBytesLength(key) == Size &&
           storage.getBytes(key, check, Size) == Size && memcmp(bytes, check, Size) == 0;
}

constexpr char LIBRARY_KEY[] = "library-v1";
constexpr unsigned LIBRARY_BYTES =
    (4 + SLOT_COUNT * 2 + PROGRAM_COUNT * (1 + PROGRAM_STEPS) + 1) * 4;
static_assert(LIBRARY_BYTES <= 1024, "Presupuesto de biblioteca");

inline void encodeLibrary(const ProgramLibrary& lib, uint8_t (&bytes)[LIBRARY_BYTES])
{
    unsigned o = 0;
    binaryPut(bytes, o, 0x484C4201u);
    binaryPut(bytes, o, 1);
    binaryPut(bytes, o, LIBRARY_BYTES);
    binaryPut(bytes, o, lib.revision);
    for (const auto& s : lib.slots)
    {
        binaryPut(bytes, o, s.temp);
        binaryPut(bytes, o, s.hours);
    }
    for (const auto& p : lib.programs)
    {
        binaryPut(bytes, o, p.count);
        for (auto slot : p.slots)
            binaryPut(bytes, o, slot);
    }
    binaryPut(bytes, o, binaryHash(bytes, LIBRARY_BYTES - 4));
}

inline bool decodeLibrary(const uint8_t (&bytes)[LIBRARY_BYTES], ProgramLibrary& lib)
{
    unsigned o = 0;
    if (binaryGet(bytes, o) != 0x484C4201u || binaryGet(bytes, o) != 1 ||
        binaryGet(bytes, o) != LIBRARY_BYTES)
        return false;
    lib.revision = binaryGet(bytes, o);
    for (auto& s : lib.slots)
    {
        s.temp = binaryGet(bytes, o);
        s.hours = binaryGet(bytes, o);
    }
    for (auto& p : lib.programs)
    {
        p.count = binaryGet(bytes, o);
        for (auto& slot : p.slots)
            slot = binaryGet(bytes, o);
    }
    return binaryGet(bytes, o) == binaryHash(bytes, LIBRARY_BYTES - 4) && validLibrary(lib);
}

template <typename Storage>
bool loadLibrary(Storage& storage, ProgramLibrary& lib)
{
    lib = ProgramLibrary{};
    if (!storage.isKey(LIBRARY_KEY))
        return true;
    uint8_t bytes[LIBRARY_BYTES]{};
    return storage.getBytesLength(LIBRARY_KEY) == sizeof(bytes) &&
           storage.getBytes(LIBRARY_KEY, bytes, sizeof(bytes)) == sizeof(bytes) &&
           decodeLibrary(bytes, lib);
}
template <typename Storage>
bool writeLibrary(Storage& storage, const ProgramLibrary& lib)
{
    if (!validLibrary(lib))
        return false;
    uint8_t bytes[LIBRARY_BYTES]{};
    encodeLibrary(lib, bytes);
    return verifiedBlob(storage, LIBRARY_KEY, bytes);
}
