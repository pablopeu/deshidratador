#pragma once
#include "CycleStorage.h"
#include "ProgramStorage.h"
#include <initializer_list>  // Biblioteca estandar C++

constexpr char RUN_KEY[] = "run-v2";
// El nombre de clave se conserva: versiones viejas deben bloquear, no leer un registro historico.
constexpr uint32_t RUN_FORMAT = 3;
constexpr uint32_t RUN_STOPPED_FORMAT = 4;
constexpr unsigned RUN_BYTES = (3 + 7 + 9 + PROGRAM_STEPS * 3 + 1) * 4;
static_assert(RUN_BYTES <= 512, "Presupuesto de ejecucion");
struct RunRecord
{
    Record cycle{};
    ProgramRun program;
    uint32_t suspendedPhase = 0;
    uint32_t stoppedPhase = 0;
};

inline bool validRunRecord(const RunRecord& r)
{
    if (!validRecord(r.cycle) || !validRun(r.program) || r.suspendedPhase > 2 ||
        (r.suspendedPhase && r.cycle.phase != (uint32_t)Phase::SensorFault) ||
        (r.suspendedPhase == (uint32_t)Phase::Preheat && r.cycle.elapsedMs != 0))
        return false;
    if (r.stoppedPhase)
    {
        const Phase phase = (Phase)r.cycle.phase;
        if (r.suspendedPhase || r.stoppedPhase > 2 ||
            (phase != Phase::Idle && phase != Phase::SensorFault) ||
            (r.stoppedPhase == (uint32_t)Phase::Preheat && r.cycle.elapsedMs != 0) ||
            r.cycle.elapsedMs >= r.cycle.hours * 3600000u)
            return false;
    }
    if (r.program.combined())
    {
        const auto& step = r.program.steps[r.program.index];
        if (r.cycle.temp != step.temp || r.cycle.hours != step.hours ||
            r.cycle.elapsedMs > step.hours * 3600000u)
            return false;
        if ((Phase)r.cycle.phase == Phase::Running && r.cycle.elapsedMs == step.hours * 3600000u)
            return false;
        if ((Phase)r.cycle.phase == Phase::Preheat && r.cycle.elapsedMs != 0)
            return false;
        if ((Phase)r.cycle.phase == Phase::Done && r.program.index + 1 != r.program.count)
            return false;
    }
    else if (r.cycle.temp != r.program.manualTemp || r.cycle.hours != r.program.manualHours)
        return false;
    return true;
}

inline void encodeRun(const RunRecord& r, uint8_t (&bytes)[RUN_BYTES])
{
    unsigned o = 0;
    binaryPut(bytes, o, 0x48525502u);
    binaryPut(bytes, o, r.stoppedPhase ? RUN_STOPPED_FORMAT : RUN_FORMAT);
    binaryPut(bytes, o, RUN_BYTES);
    for (auto value : {r.cycle.magic, r.cycle.temp, r.cycle.hours, r.cycle.phase, r.cycle.elapsedMs,
                       r.cycle.rtcStamp, r.cycle.hash})
        binaryPut(bytes, o, value);
    const auto& p = r.program;
    for (auto value : {(uint32_t)(p.selected + 1), p.count, p.index, p.revision, p.serial,
                       p.manualTemp, p.manualHours, p.wait,
                       r.stoppedPhase ? r.stoppedPhase : r.suspendedPhase})
        binaryPut(bytes, o, value);
    for (const auto& step : p.steps)
        for (auto value : {step.slot, step.temp, step.hours})
            binaryPut(bytes, o, value);
    binaryPut(bytes, o, binaryHash(bytes, RUN_BYTES - 4));
}

inline bool decodeRun(const uint8_t (&bytes)[RUN_BYTES], RunRecord& r)
{
    unsigned o = 0;
    if (binaryGet(bytes, o) != 0x48525502u)
        return false;
    const auto format = binaryGet(bytes, o);
    if ((format != 2 && format != RUN_FORMAT && format != RUN_STOPPED_FORMAT) ||
        binaryGet(bytes, o) != RUN_BYTES)
        return false;
    r.cycle.magic = binaryGet(bytes, o);
    r.cycle.temp = binaryGet(bytes, o);
    r.cycle.hours = binaryGet(bytes, o);
    r.cycle.phase = binaryGet(bytes, o);
    r.cycle.elapsedMs = binaryGet(bytes, o);
    r.cycle.rtcStamp = binaryGet(bytes, o);
    r.cycle.hash = binaryGet(bytes, o);
    const auto selected = binaryGet(bytes, o);
    if (selected > PROGRAM_COUNT)
        return false;
    r.program.selected = (int)selected - 1;
    r.program.count = binaryGet(bytes, o);
    r.program.index = binaryGet(bytes, o);
    r.program.revision = binaryGet(bytes, o);
    r.program.serial = binaryGet(bytes, o);
    r.program.manualTemp = binaryGet(bytes, o);
    r.program.manualHours = binaryGet(bytes, o);
    r.program.wait = binaryGet(bytes, o);
    const uint32_t previous = binaryGet(bytes, o);
    r.suspendedPhase = format == RUN_STOPPED_FORMAT ? 0 : previous;
    r.stoppedPhase = format == RUN_STOPPED_FORMAT ? previous : 0;
    if ((format == 2 && previous != 0) || (format == RUN_STOPPED_FORMAT && previous == 0))
        return false;
    for (auto& step : r.program.steps)
    {
        step.slot = binaryGet(bytes, o);
        step.temp = binaryGet(bytes, o);
        step.hours = binaryGet(bytes, o);
    }
    return binaryGet(bytes, o) == binaryHash(bytes, RUN_BYTES - 4) && validRunRecord(r);
}

template <typename Storage>
bool writeRun(Storage& storage, const RunRecord& r)
{
    if (!validRunRecord(r))
        return false;
    uint8_t bytes[RUN_BYTES]{};
    encodeRun(r, bytes);
    return verifiedBlob(storage, RUN_KEY, bytes);
}

template <typename Storage>
bool loadRun(Storage& storage, RunRecord& r, CycleLoad& legacy)
{
    if (storage.isKey(RUN_KEY))
    {
        legacy = CycleLoad{};
        legacy.source = CycleSource::Canonical;
        uint8_t bytes[RUN_BYTES]{};
        legacy.ok = storage.getBytesLength(RUN_KEY) == sizeof(bytes) &&
                    storage.getBytes(RUN_KEY, bytes, sizeof(bytes)) == sizeof(bytes) &&
                    decodeRun(bytes, r);
        if (legacy.ok)
        {
            legacy.record = r.cycle;
            unsigned offset = 4;
            // Migracion en la misma clave, con escritura/relectura verificada e idempotente.
            if (binaryGet(bytes, offset) == 2)
                legacy.ok = writeRun(storage, r);
        }
        return legacy.ok;
    }
    legacy = loadCycle(storage);
    if (!legacy.ok)
        return false;
    r = RunRecord{};
    r.cycle = legacy.record;
    r.program.manualTemp = r.cycle.temp;
    r.program.manualHours = r.cycle.hours;
    return writeRun(storage, r);
}

inline RunRecord runRecord(const Oven& oven, uint32_t stamp)
{
    return {oven.record(stamp), oven.program, (uint32_t)oven.suspendedPhase,
            (uint32_t)oven.stoppedPhase};
}
inline void restoreRun(Oven& oven, const RunRecord& r, uint32_t now)
{
    oven.restore(r.cycle, now);
    oven.program = r.program;
    oven.suspendedPhase = (Phase)r.suspendedPhase;
    oven.stoppedPhase = (Phase)r.stoppedPhase;
    if (oven.sensorObserving())
        oven.cycleFaults.addSensor(SensorIssue::Unknown);
}

// Evaluar el estado guardado aunque restore haya terminado o parado un legado.
inline Phase storedPhaseForRecovery(const RunRecord& r, const CycleLoad& source)
{
    return source.stoppedLegacy ? Phase::Running
           : r.suspendedPhase ? (Phase)r.suspendedPhase : (Phase)r.cycle.phase;
}
