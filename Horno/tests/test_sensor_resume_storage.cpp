#include "../RunStorage.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// Doble de Preferences: fallas solo al migrar, no durante la lectura inicial.
struct Memory
{
    std::map<std::string, std::vector<uint8_t>> data;
    unsigned writes = 0;
    int failure = 0;
    bool isKey(const char* key)
    {
        return data.count(key);
    }
    size_t getBytesLength(const char* key)
    {
        return data[key].size();
    }
    size_t getBytes(const char* key, void* out, size_t size)
    {
        if (data[key].size() != size)
            return 0;
        memcpy(out, data[key].data(), size);
        if (writes && failure == 4)
            ((uint8_t*)out)[0] ^= 1;
        return size;
    }
    size_t putBytes(const char* key, const void* in, size_t size)
    {
        ++writes;
        if (failure == 1)
            return 0;
        if (failure == 3)
            return size;
        auto bytes = (const uint8_t*)in;
        const auto length = failure == 2 ? size - 1 : size;
        data[key] = {bytes, bytes + length};
        return length;
    }
};

void word(uint8_t (&bytes)[RUN_BYTES], unsigned offset, uint32_t value)
{
    binaryPut(bytes, offset, value);
    offset = RUN_BYTES - 4;
    binaryPut(bytes, offset, binaryHash(bytes, RUN_BYTES - 4));
}
void seed(Memory& memory, const RunRecord& record, bool old)
{
    uint8_t bytes[RUN_BYTES]{};
    encodeRun(record, bytes);
    if (old)
        word(bytes, 4, 2);
    memory.data[RUN_KEY] = {bytes, bytes + RUN_BYTES};
    // Un legado distinto nunca debe prevalecer sobre la clave existente.
    Oven legacy;
    const auto previous = legacy.record(0);
    const auto raw = (const uint8_t*)&previous;
    memory.data[CYCLE_KEY] = {raw, raw + sizeof(previous)};
}
RunRecord fixture(Phase phase, bool combined)
{
    Oven oven;
    if (combined)
    {
        ProgramLibrary lib;
        lib.revision = 27;
        lib.slots[0] = {60, 8};
        lib.slots[1] = {40, 9};
        lib.programs[3].count = 3;
        lib.programs[3].slots[0] = 0;
        lib.programs[3].slots[1] = 1;
        lib.programs[3].slots[2] = 0;
        assert(oven.selectProgram(lib, 3, 0));
        oven.program.index = 2;
    }
    oven.phase = phase;
    oven.elapsedMs = phase == Phase::Preheat ? 0 : 7u * 3600000u;
    return runRecord(oven, 1800000000);
}
int main()
{
    for (bool combined : {false, true})
        for (Phase phase : {Phase::Preheat, Phase::Running, Phase::SensorFault, Phase::Done})
        {
            Memory memory;
            const auto original = fixture(phase, combined);
            seed(memory, original, true);
            RunRecord loaded;
            CycleLoad source;
            assert(loadRun(memory, loaded, source) && memory.writes == 1);
            uint8_t wanted[RUN_BYTES]{};
            encodeRun(original, wanted);
            assert(!memcmp(memory.data[RUN_KEY].data(), wanted, RUN_BYTES));
            assert(loaded.suspendedPhase == 0); // v2 no guardaba el origen: no inventarlo.
            assert(loadRun(memory, loaded, source) && memory.writes == 1);
        }
    puts("PASS container 2 to 3 preserves every phase, seven-hour counter and frozen step; verified migration is idempotent");

    for (int failure : {1, 2, 3, 4})
    {
        Memory memory;
        seed(memory, fixture(Phase::Running, true), true);
        memory.failure = failure;
        RunRecord loaded;
        CycleLoad source;
        assert(!loadRun(memory, loaded, source) && memory.writes == 1);
        memory.failure = 0;
        assert(loadRun(memory, loaded, source) == (failure != 2));
        if (failure == 2)
            assert(memory.writes == 1); // Registro parcial existente: sin rescate del legado.
    }
    puts("PASS interrupted/failed/partial/stale/corrupt migration blocks and never falls back to historical cycle");

    for (Phase previous : {Phase::Preheat, Phase::Running})
    {
        auto record = fixture(previous, true);
        record.cycle.phase = (uint32_t)Phase::SensorFault;
        record.cycle.hash = recordHash(record.cycle);
        record.suspendedPhase = (uint32_t)previous;
        Memory memory;
        seed(memory, record, false);
        RunRecord loaded;
        CycleLoad source;
        assert(loadRun(memory, loaded, source) && memory.writes == 0);
        Oven restored;
        restoreRun(restored, loaded, 100);
        assert(restored.phase == Phase::SensorFault && restored.suspendedPhase == previous);
        assert(recoveryBlocked(storedPhaseForRecovery(loaded, source), CycleReset::Watchdog, true));
        assert(recoveryBlocked(storedPhaseForRecovery(loaded, source), CycleReset::Panic, true));
        for (auto reset : {CycleReset::Software, CycleReset::PowerOn, CycleReset::Brownout})
            assert(!recoveryBlocked(storedPhaseForRecovery(loaded, source), reset, true));
        restored.sample(40, 1000);
        restored.sample(40, 2000);
        restored.sample(40, 3000);
        assert(restored.resumeSensorCycle(3000));
        assert(restored.phase == previous && restored.elapsedMs == record.cycle.elapsedMs);
        assert(restored.program.index == 2 && restored.program.revision == 27);
        assert(restored.program.serial == record.program.serial);
        if (previous == Phase::Running)
            assert(restored.duration() - restored.elapsedMs == 3600000u);
        uint8_t bytes[RUN_BYTES]{};
        encodeRun(record, bytes);
        for (unsigned i = 0; i < RUN_BYTES; ++i)
        {
            bytes[i] ^= 1;
            assert(!decodeRun(bytes, loaded));
            bytes[i] ^= 1;
        }
    }
    puts("PASS saved fault resumes exact phase/counter/frozen step across reboot; watchdog policy and every-byte integrity remain enforced");

    for (unsigned offset : {4u, 8u, 36u, RUN_BYTES - 4})
    {
        Memory memory;
        seed(memory, fixture(Phase::Running, true), true);
        memory.data[RUN_KEY][offset] ^= 1;
        RunRecord loaded;
        CycleLoad source;
        assert(!loadRun(memory, loaded, source) && memory.writes == 0);
    }
    uint8_t bytes[RUN_BYTES]{};
    RunRecord loaded;
    auto record = fixture(Phase::SensorFault, false);
    encodeRun(record, bytes);
    word(bytes, 72, 3);
    assert(!decodeRun(bytes, loaded));
    word(bytes, 72, (uint32_t)Phase::Preheat);
    assert(!decodeRun(bytes, loaded)); // Preheat no admite siete horas acumuladas.
    word(bytes, 72, (uint32_t)Phase::Running);
    assert(decodeRun(bytes, loaded));
    word(bytes, 4, 2);
    assert(!decodeRun(bytes, loaded)); // Reservado v2 debe seguir en cero.
    encodeRun(fixture(Phase::Running, false), bytes);
    word(bytes, 72, (uint32_t)Phase::Running);
    assert(!decodeRun(bytes, loaded)); // Origen suspendido solo con SensorFault.
    for (size_t length : {size_t(0), size_t(1), size_t(RUN_BYTES - 1), size_t(RUN_BYTES + 1)})
    {
        Memory memory;
        seed(memory, record, false);
        memory.data[RUN_KEY] = std::vector<uint8_t>(length);
        CycleLoad source;
        assert(!loadRun(memory, loaded, source) && memory.writes == 0);
    }
    puts("PASS invalid metadata, incompatible versions and corrupt existing key fail closed; Record layout and key remain unchanged");
}
