#pragma once
#include "Config.h"
#include "ProgramName.h"
#include <stdint.h>  // Biblioteca estandar C++

constexpr unsigned SLOT_COUNT = 10, PROGRAM_COUNT = 10, PROGRAM_STEPS = 20;

struct ProgramSlot
{
    uint32_t temp = 0, hours = 0;
    bool defined() const
    {
        return temp != 0;
    }
};

inline bool validSlot(const ProgramSlot& s, bool allowEmpty = true)
{
    return (allowEmpty && !s.temp && !s.hours) ||
           (s.temp >= cfg::MIN_TEMP && s.temp <= cfg::MAX_TEMP && s.hours >= cfg::MIN_HOURS &&
            s.hours <= cfg::MAX_HOURS);
}

struct ProgramDefinition
{
    uint32_t count = 0;
    uint32_t slots[PROGRAM_STEPS]{};
    char name[PROGRAM_NAME_LENGTH + 1]{};
};

struct ProgramLibrary
{
    uint32_t revision = 0;
    ProgramSlot slots[SLOT_COUNT]{};
    ProgramDefinition programs[PROGRAM_COUNT]{};
};

inline bool validDefinition(const ProgramDefinition& p, const ProgramLibrary& lib)
{
    if (p.count > PROGRAM_STEPS || !validProgramName(p.name))
        return false;
    for (unsigned i = 0; i < PROGRAM_STEPS; ++i)
        if (i < p.count ? p.slots[i] >= SLOT_COUNT || !lib.slots[p.slots[i]].defined()
                        : p.slots[i] != 0)
            return false;
    return true;
}

inline bool validLibrary(const ProgramLibrary& lib)
{
    for (const auto& slot : lib.slots)
        if (!validSlot(slot))
            return false;
    for (const auto& program : lib.programs)
        if (!validDefinition(program, lib))
            return false;
    return true;
}

inline bool slotUsed(const ProgramLibrary& lib, unsigned slot)
{
    for (const auto& p : lib.programs)
        for (unsigned i = 0; i < p.count; ++i)
            if (p.slots[i] == slot)
                return true;
    return false;
}

struct FrozenStep
{
    uint32_t slot = 0, temp = 0, hours = 0;
};

// Copia inmutable durante marcha; no contiene tiempos absolutos millis ni salida GPIO.
struct ProgramRun
{
    int32_t selected = -1;
    uint32_t count = 0, index = 0, revision = 0, serial = 0;
    uint32_t manualTemp = cfg::DEFAULT_TEMP, manualHours = cfg::DEFAULT_HOURS;
    uint32_t wait = 0;  // 0 manual/inactivo, 1 subida, 2 bajada.
    FrozenStep steps[PROGRAM_STEPS]{};
    bool combined() const
    {
        return selected >= 0;
    }
    uint64_t totalMs() const
    {
        uint64_t result = 0;
        for (unsigned i = 0; i < count; ++i)
            result += (uint64_t)steps[i].hours * 3600000u;
        return result;
    }
    uint64_t passedMs(uint32_t elapsed) const
    {
        uint64_t result = elapsed;
        for (unsigned i = 0; i < index && i < count; ++i)
            result += (uint64_t)steps[i].hours * 3600000u;
        return result;
    }
};

inline bool validRun(const ProgramRun& run)
{
    if (!validSlot({run.manualTemp, run.manualHours}, false) || run.wait > 2)
        return false;
    if (run.selected < -1 || run.selected >= (int)PROGRAM_COUNT)
        return false;
    if (run.combined() ? !run.count || run.count > PROGRAM_STEPS || run.index >= run.count
                       : run.count || run.index || run.revision || run.wait)
        return false;
    for (unsigned i = 0; i < PROGRAM_STEPS; ++i)
    {
        const auto& step = run.steps[i];
        if (i < run.count ? step.slot >= SLOT_COUNT || !validSlot({step.temp, step.hours}, false)
                          : step.slot || step.temp || step.hours)
            return false;
    }
    return true;
}
