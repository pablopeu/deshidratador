#include "../RunStorage.h"
#include "../OvenNetwork.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

// Doble de Preferences con interrupciones y agotamiento, sin hardware.
struct Memory
{
    std::map<std::string, std::vector<uint8_t>> data;
    bool fail = false, partial = false, corrupt = false, stale = false;
    unsigned writes = 0;
    bool isKey(const char* key)
    {
        return data.count(key);
    }
    size_t getBytesLength(const char* key)
    {
        const auto it = data.find(key);
        return it == data.end() ? 0 : it->second.size();
    }
    size_t getBytes(const char* key, void* out, size_t length)
    {
        const auto it = data.find(key);
        if (it == data.end() || it->second.size() != length)
            return 0;
        memcpy(out, it->second.data(), length);
        if (corrupt)
            ((uint8_t*)out)[0] ^= 1;
        return length;
    }
    size_t putBytes(const char* key, const void* in, size_t length)
    {
        ++writes;
        if (fail)
            return 0;
        if (stale)
            return length;
        const auto bytes = (const uint8_t*)in;
        if (partial)
            --length;
        data[key] = {bytes, bytes + length};
        return length;
    }
    void seed(const char* key, const Record& record)
    {
        const auto bytes = (const uint8_t*)&record;
        data[key] = {bytes, bytes + sizeof(record)};
    }
};

ProgramLibrary example()
{
    ProgramLibrary lib;
    lib.revision = 1;
    lib.slots[0] = {80, 2};
    lib.slots[1] = {50, 3};
    lib.slots[2] = {60, 4};
    lib.programs[0].count = 4;
    const uint32_t ids[] = {0, 1, 0, 2};
    memcpy(lib.programs[0].slots, ids, sizeof(ids));
    return lib;
}
void at(Oven& oven, uint32_t now, float temp)
{
    oven.sample(temp, now);
    oven.tick(now);
}
void advance(Oven& oven, uint32_t& now, uint32_t ms, float temp)
{
    while (ms)
    {
        const auto step = ms > 1000 ? 1000 : ms;
        now += step;
        at(oven, now, temp);
        ms -= step;
    }
}
void commit(Oven& oven, Memory& memory)
{
    assert(writeRun(memory, runRecord(oven, 0)));
    oven.stepPending = oven.dirty = false;
}
int main()
{
    {
        Memory memory;
        ProgramLibrary lib;
        assert(loadLibrary(memory, lib) && memory.writes == 0 && !lib.slots[0].defined());
        lib = example();
        assert(writeLibrary(memory, lib));
        ProgramLibrary check;
        assert(loadLibrary(memory, check));
        uint8_t bytes[LIBRARY_BYTES], same[LIBRARY_BYTES];
        encodeLibrary(lib, bytes);
        encodeLibrary(check, same);
        assert(!memcmp(bytes, same, sizeof(bytes)));
        assert(LIBRARY_BYTES == 1020 && LEGACY_LIBRARY_BYTES == 940 && RUN_BYTES == 320);
        for (unsigned i = 0; i < sizeof(bytes); ++i)
        {
            bytes[i] ^= 1;
            assert(!decodeLibrary(bytes, check));
            bytes[i] ^= 1;
        }
        assert(slotUsed(lib, 0) && !slotUsed(lib, 3));
        lib.slots[0] = {19, 2};
        assert(!writeLibrary(memory, lib));
        lib = example();
        lib.programs[0].slots[4] = 1;
        assert(!validLibrary(lib));
        lib = example();
        lib.programs[0].slots[0] = 10;
        assert(!validLibrary(lib));
        lib = example();
        lib.programs[0].count = 21;
        assert(!validLibrary(lib));
        lib = example();
        lib.slots[0] = {};
        assert(!validLibrary(lib));
        for (auto settings : {ProgramSlot{20, 1}, ProgramSlot{80, 99}})
            assert(validSlot(settings, false));
        puts("PASS library bounds, repeated references, canonical bytes and every-byte corruption");
    }
    {
        for (int mode = 0; mode < 4; ++mode)
        {
            Memory memory;
            if (mode == 0)
                memory.fail = true;
            if (mode == 1)
                memory.partial = true;
            if (mode == 2)
                memory.corrupt = true;
            if (mode == 3)
                memory.stale = true;
            assert(!writeLibrary(memory, example()));
            if (mode == 1)
            {
                memory.partial = false;
                ProgramLibrary lib;
                assert(!loadLibrary(memory, lib));
            }
        }
        puts("PASS library failed, partial, stale and corrupt readback writes fail closed");
    }
    {
        for (Phase phase :
             {Phase::Idle, Phase::Preheat, Phase::Running, Phase::Done, Phase::SensorFault,
              Phase::Overheat, Phase::StorageFault, Phase::SystemFault})
        {
            Oven original;
            original.setTemp(33, 0);
            original.setHours(7, 0);
            original.phase = phase;
            original.elapsedMs = 5432100;
            Memory memory;
            memory.seed(CYCLE_KEY, original.record(123));
            RunRecord restored;
            CycleLoad source;
            assert(loadRun(memory, restored, source));
            assert(restored.cycle.temp == 33 && restored.cycle.hours == 7 &&
                   restored.cycle.phase == (uint32_t)phase && restored.cycle.elapsedMs == 5432100);
            const auto writes = memory.writes;
            memory.seed(CYCLE_KEY, Oven{}.record(0));
            assert(loadRun(memory, restored, source) && memory.writes == writes &&
                   restored.cycle.temp == 33);
            Oven after;
            restoreRun(after, restored, 0);
            assert(after.program.manualTemp == 33 && after.program.manualHours == 7);
            if (active(phase))
            {
                at(after, 1000, 25);
                assert(after.elapsedMs == 5432100 && !after.relay);
                at(after, 2000, 25);
                assert(after.elapsedMs == 5432100 + (phase == Phase::Running ? 1000 : 0));
            }
        }
        puts(
            "PASS v2 promotion preserves all manual phases, 33 C counter, precedence and "
            "idempotence");
    }
    {
        for (const char* key : {CYCLE_KEY, "record-debug", "record"})
        {
            Memory memory;
            Oven o;
            o.setTemp(55, 0);
            o.phase = Phase::Running;
            memory.seed(key, o.record(0));
            RunRecord r;
            CycleLoad source;
            assert(loadRun(memory, r, source));
            assert(r.cycle.phase ==
                   (uint32_t)(std::string(key) == "record" ? Phase::Idle : Phase::Running));
        }
        for (int mode = 0; mode < 4; ++mode)
        {
            Memory memory;
            Oven o;
            memory.seed(CYCLE_KEY, o.record(0));
            if (mode == 0)
                memory.fail = true;
            if (mode == 1)
                memory.partial = true;
            if (mode == 2)
                memory.corrupt = true;
            if (mode == 3)
                memory.stale = true;
            RunRecord r;
            CycleLoad source;
            assert(!loadRun(memory, r, source));
            memory.fail = memory.partial = memory.corrupt = memory.stale = false;
            assert(loadRun(memory, r, source) == (mode != 1));
        }
        Memory memory;
        RunRecord r;
        CycleLoad source;
        assert(loadRun(memory, r, source));
        for (size_t length : {size_t(0), size_t(1), size_t(RUN_BYTES - 1), size_t(RUN_BYTES + 1)})
        {
            memory.data[RUN_KEY] = std::vector<uint8_t>(length);
            assert(!loadRun(memory, r, source));
        }
        puts(
            "PASS migration priority, interruptions, partial existing v2 and corrupt records never "
            "fallback");
    }
    {
        Memory memory;
        Oven o;
        o.phase = Phase::Running;
        o.elapsedMs = o.duration();
        memory.seed(CYCLE_KEY, o.record(0));
        RunRecord r;
        CycleLoad source;
        assert(loadRun(memory, r, source));
        Oven restored;
        restoreRun(restored, r, 0);
        assert(restored.phase == Phase::Done);
        assert(recoveryBlocked(storedPhaseForRecovery(r, source), CycleReset::Watchdog, true));
        Memory old;
        old.seed("record", o.record(0));
        assert(loadRun(old, r, source) && source.stoppedLegacy);
        assert(r.cycle.phase == (uint32_t)Phase::Idle);
        assert(recoveryBlocked(storedPhaseForRecovery(r, source), CycleReset::Panic, true));
        assert(!recoveryBlocked(storedPhaseForRecovery(r, source), CycleReset::Software, true));
        assert(loadRun(old, r, source) && !source.stoppedLegacy);
        assert(!recoveryBlocked(storedPhaseForRecovery(r, source), CycleReset::Watchdog, true));
        puts(
            "PASS reset policy uses saved active phase even when restore completes or migrates "
            "stopped legacy");
    }
    {
        Oven oven;
        Memory memory;
        auto lib = example();
        uint32_t now = 0;
        at(oven, now, 25);
        assert(oven.selectProgram(lib, 0, now) && oven.start(now));
        assert(oven.phase == Phase::Preheat && oven.elapsedMs == 0);
        at(oven, ++now, 80);
        assert(oven.phase == Phase::Running);
        advance(oven, now, 2 * 3600000u, 80);
        assert(oven.program.index == 1 && oven.phase == Phase::Preheat && oven.stepPending &&
               !oven.relay);
        advance(oven, now, 10000, 50);
        assert(oven.phase == Phase::Preheat && oven.elapsedMs == 0 && !oven.relay);
        commit(oven, memory);
        advance(oven, now, 3600000u, 80);
        assert(oven.phase == Phase::Preheat && oven.elapsedMs == 0 && !oven.relay);
        lib.slots[0] = {70, 1};
        ++lib.revision;
        assert(writeLibrary(memory, lib));
        at(oven, ++now, 50);
        advance(oven, now, 3 * 3600000u, 50);
        assert(oven.program.index == 2 && oven.temp == 80 && oven.hours == 2 && oven.stepPending);
        commit(oven, memory);
        at(oven, ++now, 80);
        assert(oven.phase == Phase::Running);
        advance(oven, now, 2 * 3600000u, 80);
        commit(oven, memory);
        assert(oven.program.index == 3 && oven.phase == Phase::Preheat && oven.program.wait == 2);
        at(oven, ++now, 60);
        advance(oven, now, 4 * 3600000u, 60);
        assert(oven.phase == Phase::Done && !oven.relay);
        assert(oven.program.passedMs(oven.elapsedMs) == 11ull * 3600000u);
        assert(!oven.setTemp(50, now) && !oven.setHours(8, now));
        assert(oven.start(now) && oven.program.index == 0 && oven.elapsedMs == 0);
        assert(!oven.selectManual(now));
        assert(oven.stop(now) && oven.selectManual(now));
        assert(oven.temp == 60 && oven.hours == 8);
        puts(
            "PASS A-B-A-C, passive cooling, durable step barrier, immutable repeated A and "
            "explicit restart/manual");
    }
    {
        Oven o;
        uint32_t now = 0;
        Memory memory;
        auto lib = example();
        at(o, now, 80);
        assert(o.selectProgram(lib, 0, now) && o.start(now) && o.selectionCurrent(lib));
        advance(o, now, 2 * 3600000u - 1000, 80);
        commit(o, memory);
        at(o, now + 1000, 80);
        now += 1000;
        assert(o.stepPending && o.program.index == 1);
        Memory stale = memory;
        stale.stale = true;
        assert(!writeRun(stale, runRecord(o, 0)));
        stale.stale = false;
        RunRecord saved;
        CycleLoad source;
        assert(loadRun(stale, saved, source) && saved.program.index == 0);
        Memory interrupted = memory;
        interrupted.partial = true;
        assert(!writeRun(interrupted, runRecord(o, 0)));
        interrupted.partial = false;
        assert(!loadRun(interrupted, saved, source));
        o.fail(Phase::StorageFault, now);
        at(o, now + 10000, 25);
        assert(!o.relay && o.phase == Phase::StorageFault);
        Oven waiting;
        restoreRun(waiting, runRecord(o, 0), 0);
        assert(waiting.phase == Phase::StorageFault);
        // Nueva copia valida esperando bajar, tras escritura durable.
        o.phase = Phase::Preheat;
        o.elapsedMs = 0;
        o.stepPending = false;
        commit(o, memory);
        assert(loadRun(memory, saved, source) && saved.program.index == 1 &&
               saved.program.wait == 2);
        restoreRun(waiting, saved, 0);
        at(waiting, 1000, 25);
        assert(waiting.phase == Phase::Preheat && waiting.program.wait == 1 &&
               waiting.elapsedMs == 0 && !waiting.relay);
        at(waiting, 10000, 49);
        assert(waiting.elapsedMs == 0 && waiting.relay);
        at(waiting, 11000, 50);
        assert(waiting.phase == Phase::Running && waiting.elapsedMs == 0);
        waiting.tick(14001);
        assert(waiting.phase == Phase::SensorFault && !waiting.relay);
        at(waiting, 15000, 50);
        assert(waiting.phase == Phase::SensorFault);
        assert(waiting.acknowledge(15000) && waiting.phase == Phase::Idle);
        ++lib.revision;
        assert(!waiting.selectionCurrent(lib));
        assert(waiting.selectProgram(lib, 0, 15000) && waiting.selectionCurrent(lib));
        puts(
            "PASS step interruption never mixes counter/index; waiting recovery rechecks "
            "direction, stale latch and selection revision");
    }
    {
        Oven o;
        uint32_t now = 0xfffff000u;
        at(o, now, 80);
        assert(o.selectProgram(example(), 0, now) && o.start(now));
        advance(o, now, 15000, 80);
        assert(o.elapsedMs == 15000);
        RunRecord saved = runRecord(o, 123), decoded;
        uint8_t bytes[RUN_BYTES];
        encodeRun(saved, bytes);
        for (unsigned i = 0; i < sizeof(bytes); ++i)
        {
            bytes[i] ^= 1;
            assert(!decodeRun(bytes, decoded));
            bytes[i] ^= 1;
        }
        assert(decodeRun(bytes, decoded));
        Oven restored;
        restoreRun(restored, decoded, 0);
        at(restored, 1000, 25);
        assert(restored.elapsedMs == 15000 && !restored.relay);
        at(restored, 2000, 25);
        assert(restored.elapsedMs == 16000 && restored.phase == Phase::Running);
        assert(recoveryBlocked(restored.phase, CycleReset::Watchdog, true));
        assert(recoveryBlocked(restored.phase, CycleReset::Panic, true));
        restored.fail(Phase::SystemFault, 2000);
        at(restored, 15000, 80);
        assert(!restored.relay && !restored.start(15000));
        puts(
            "PASS v2 byte corruption, millis rollover, running recovery while cold and watchdog "
            "blocking");
    }
    {
        Oven o;
        uint32_t now = 0;
        at(o, now, 80);
        assert(o.selectProgram(example(), 0, now) && o.start(now));
        advance(o, now, 2 * 3600000u - 1000, 80);
        at(o, now + 1000, 85);
        assert(o.phase == Phase::Overheat && o.program.index == 0 && !o.relay);
        assert(!o.acknowledge(now + 1000));
        at(o, now + 2000, 82);
        assert(o.acknowledge(now + 2000) && o.phase == Phase::Idle && !o.relay);
        assert(remoteActionAllowed(Action::SelectManual) && remoteActionAllowed(Action::SaveSlot));
        assert(!remoteActionAllowed(Action::SetClock) && !remoteActionAllowed((Action)255));
        assert(remoteActionAllowed(Action::Start) && remoteActionAllowed(Action::Stop));
        ProgramLibrary lib = example();
        lib.programs[1].count = 20;
        for (auto& slot : lib.programs[1].slots)
            slot = 3;
        lib.slots[3] = {80, 99};
        assert(o.selectProgram(lib, 1, now + 2000));
        assert(o.program.totalMs() == 1980ull * 3600000u && o.program.totalMs() > UINT32_MAX);
        puts(
            "PASS fault before advance, thermal RESET, explicit remote allowlist and 1980-hour "
            "totals");
    }
}
