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

constexpr char LIBRARY_KEY[] = "library-v2";
constexpr char LEGACY_LIBRARY_KEY[] = "library-v1";
constexpr unsigned LEGACY_LIBRARY_BYTES =
    (4 + SLOT_COUNT * 2 + PROGRAM_COUNT * (1 + PROGRAM_STEPS) + 1) * 4;
constexpr unsigned LIBRARY_BYTES = LEGACY_LIBRARY_BYTES + PROGRAM_COUNT * PROGRAM_NAME_LENGTH;
static_assert(LIBRARY_BYTES <= 1024, "Presupuesto de biblioteca");

template <unsigned Size>
inline void encodeLibraryVersion(const ProgramLibrary& lib, uint8_t (&bytes)[Size])
{
    static_assert(Size == LIBRARY_BYTES || Size == LEGACY_LIBRARY_BYTES, "Formato de biblioteca");
    constexpr bool names = Size == LIBRARY_BYTES;
    unsigned o = 0;
    binaryPut(bytes, o, names ? 0x484C4202u : 0x484C4201u);
    binaryPut(bytes, o, names ? 2 : 1);
    binaryPut(bytes, o, Size);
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
        if (names)
            for (unsigned i = 0; i < PROGRAM_NAME_LENGTH; ++i)
                bytes[o++] = (uint8_t)p.name[i];
    }
    binaryPut(bytes, o, binaryHash(bytes, Size - 4));
}
inline void encodeLibrary(const ProgramLibrary& lib, uint8_t (&bytes)[LIBRARY_BYTES])
{
    encodeLibraryVersion(lib, bytes);
}

template <unsigned Size>
inline bool decodeLibraryVersion(const uint8_t (&bytes)[Size], ProgramLibrary& lib)
{
    static_assert(Size == LIBRARY_BYTES || Size == LEGACY_LIBRARY_BYTES, "Formato de biblioteca");
    constexpr bool names = Size == LIBRARY_BYTES;
    unsigned o = 0;
    if (binaryGet(bytes, o) != (names ? 0x484C4202u : 0x484C4201u) ||
        binaryGet(bytes, o) != (names ? 2u : 1u) || binaryGet(bytes, o) != Size)
        return false;
    lib = ProgramLibrary{};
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
        if (names)
            for (unsigned i = 0; i < PROGRAM_NAME_LENGTH; ++i)
                p.name[i] = (char)bytes[o++];
    }
    return binaryGet(bytes, o) == binaryHash(bytes, Size - 4) && validLibrary(lib);
}
inline bool decodeLibrary(const uint8_t (&bytes)[LIBRARY_BYTES], ProgramLibrary& lib)
{
    return decodeLibraryVersion(bytes, lib);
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
template <typename Storage>
bool loadLibrary(Storage& storage, ProgramLibrary& lib)
{
    lib = ProgramLibrary{};
    ProgramLibrary candidate;
    if (storage.isKey(LIBRARY_KEY))
    {
        uint8_t bytes[LIBRARY_BYTES]{};
        if (storage.getBytesLength(LIBRARY_KEY) != sizeof(bytes) ||
            storage.getBytes(LIBRARY_KEY, bytes, sizeof(bytes)) != sizeof(bytes) ||
            !decodeLibrary(bytes, candidate))
            return false;
    }
    else
    {
        if (!storage.isKey(LEGACY_LIBRARY_KEY))
            return true;
        uint8_t bytes[LEGACY_LIBRARY_BYTES]{};
        if (storage.getBytesLength(LEGACY_LIBRARY_KEY) != sizeof(bytes) ||
            storage.getBytes(LEGACY_LIBRARY_KEY, bytes, sizeof(bytes)) != sizeof(bytes) ||
            !decodeLibraryVersion(bytes, candidate) || !writeLibrary(storage, candidate))
            return false;
    }
    // Nunca exponer datos parcialmente decodificados a la UI ni a una respuesta de red.
    lib = candidate;
    return true;
}
