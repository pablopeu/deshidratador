#pragma once
#include <stddef.h>  // Biblioteca estandar C++
#include <stdint.h>  // Biblioteca estandar C++
#include <stdio.h>  // Biblioteca estandar C++
#include <string.h>  // Biblioteca estandar C++

constexpr unsigned PROGRAM_NAME_LENGTH = 8;

inline bool programNameChar(unsigned c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_';
}
inline bool validProgramName(const char (&name)[PROGRAM_NAME_LENGTH + 1])
{
    bool ended = false;
    for (unsigned i = 0; i <= PROGRAM_NAME_LENGTH; ++i)
    {
        if (!name[i])
            ended = true;
        else if (ended || i == PROGRAM_NAME_LENGTH || !programNameChar((uint8_t)name[i]))
            return false;
    }
    return ended;
}

// Convertir UTF-8 latino a ASCII; no cortar bytes multibyte ni admitir controles del LCD.
inline void sanitizeProgramName(const char* input, char (&out)[PROGRAM_NAME_LENGTH + 1])
{
    memset(out, 0, sizeof(out));
    unsigned length = 0;
    bool space = false;
    const auto* p = (const unsigned char*)input;
    while (p && *p && length < PROGRAM_NAME_LENGTH)
    {
        unsigned c = *p++;
        if (c >= 0x80)
        {
            if (c != 0xC3 || !*p || (*p & 0xC0) != 0x80)
                continue;
            c = *p++;
            if (c == 0x9F)
                continue;
            if (c >= 0xA0 && c <= 0xBF)
                c -= 0x20;
            if (c >= 0x80 && c <= 0x85)
                c = 'A';
            else if (c == 0x87)
                c = 'C';
            else if (c >= 0x88 && c <= 0x8B)
                c = 'E';
            else if (c >= 0x8C && c <= 0x8F)
                c = 'I';
            else if (c == 0x91)
                c = 'N';
            else if (c >= 0x92 && c <= 0x96)
                c = 'O';
            else if (c >= 0x99 && c <= 0x9C)
                c = 'U';
            else if (c == 0x9D || c == 0x9F)
                c = 'Y';
            else
                continue;
        }
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
        {
            space = length != 0;
            continue;
        }
        if (!programNameChar(c))
            continue;
        if (space)
        {
            // No dejar un espacio al final si no queda lugar para la siguiente letra.
            if (length + 1 == PROGRAM_NAME_LENGTH)
                break;
            out[length++] = ' ';
            space = false;
        }
        out[length++] = (char)c;
    }
}

inline void formatProgramLabel(char* out, size_t size, unsigned id, const char* name,
                               unsigned count, unsigned width = 19)
{
    const char* separator = *name ? " " : "";
    if (!count)
        snprintf(out, size, "P%02u%s%s vacio", id + 1, separator, name);
    else
    {
        snprintf(out, size, "P%02u%s%s %02u pasos", id + 1, separator, name, count);
        if (strlen(out) > width)
            snprintf(out, size, "P%02u%s%s %02u p.", id + 1, separator, name, count);
    }
}
