#include "../CycleStorage.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

// Doble del almacen binario. Simula cortes, escrituras cortas y lecturas corruptas.
struct Storage
{
    std::map<std::string, std::vector<unsigned char>> data;
    bool failWrite = false, partialWrite = false, corruptRead = false, staleWrite = false;
    unsigned writes = 0;
    bool isKey(const char* key) { return data.count(key); }
    size_t getBytesLength(const char* key) { return data[key].size(); }
    size_t getBytes(const char* key, void* out, size_t length)
    {
        if (data[key].size() != length)
            return 0;
        memcpy(out, data[key].data(), length);
        if (corruptRead && std::string(key) == CYCLE_KEY)
            static_cast<unsigned char*>(out)[0] ^= 1;
        return length;
    }
    size_t putBytes(const char* key, const void* in, size_t length)
    {
        ++writes;
        if (failWrite)
            return 0;
        if (staleWrite)
            return length;
        auto bytes = static_cast<const unsigned char*>(in);
        if (partialWrite)
            --length;
        data[key] = {bytes, bytes + length};
        return length;
    }
    void seed(const char* key, Record r)
    {
        auto bytes = reinterpret_cast<const unsigned char*>(&r);
        data[key] = {bytes, bytes + sizeof(r)};
    }
};

Record makeRecord(int temp = 27, Phase phase = Phase::Running)
{
    Oven oven;
    oven.temp = temp;
    oven.hours = 4;
    oven.phase = phase;
    oven.elapsedMs = 120000;
    return oven.record(1700000000);
}

int main()
{
    {
        Storage storage;
        auto loaded = loadCycle(storage);
        assert(loaded.ok && loaded.source == CycleSource::Defaults);
        assert(loaded.record.temp == 60 && loaded.record.hours == 8);
        assert(loaded.record.phase == (uint32_t)Phase::Idle && storage.writes == 1);
        auto second = loadCycle(storage);
        assert(second.ok && second.source == CycleSource::Canonical && storage.writes == 1);
        puts("PASS default canonical creation and idempotent second boot");
    }
    {
        Storage storage;
        auto original = makeRecord();
        storage.seed("record-debug", original);
        storage.seed("record", makeRecord(60));
        auto before = storage.data;
        auto loaded = loadCycle(storage);
        assert(loaded.ok && loaded.source == CycleSource::DebugLegacy);
        assert(!memcmp(&loaded.record, &original, sizeof(original)));
        assert(storage.data["record-debug"] == before["record-debug"]);
        assert(storage.data["record"] == before["record"]);
        storage.seed("record-debug", makeRecord(70));
        auto second = loadCycle(storage);
        assert(second.ok && second.source == CycleSource::Canonical && second.record.temp == 27);
        puts("PASS debug legacy priority preserves settings, phase, counter and ignores later legacy changes");
    }
    {
        for (Phase phase : {Phase::Preheat, Phase::Running, Phase::SensorFault, Phase::Overheat,
                            Phase::StorageFault, Phase::SystemFault, Phase::Done, Phase::Idle})
        {
            Storage storage;
            Record original = makeRecord(55, phase);
            storage.seed("record", original);
            auto loaded = loadCycle(storage);
            assert(loaded.ok && loaded.record.temp == 55 && loaded.record.hours == 4);
            assert(loaded.record.phase == (uint32_t)(active(phase) ? Phase::Idle : phase));
            assert(loaded.record.elapsedMs == (active(phase) ? 0 : original.elapsedMs));
            assert(loaded.stoppedLegacy == active(phase));
            assert(validRecord(loaded.record));
            Storage debug;
            debug.seed("record-debug", original);
            auto debugLoad = loadCycle(debug);
            assert(debugLoad.ok && !memcmp(&debugLoad.record, &original, sizeof(original)));
        }
        puts("PASS old active record imports stopped; both legacy formats preserve latched faults and completed state");
    }
    {
        for (const char* key : {"cycle", "record-debug", "record"})
        {
            for (int corruption = 0; corruption < 8; ++corruption)
            {
                Storage storage;
                storage.seed("record", makeRecord(60));
                Record r = makeRecord(60);
                switch (corruption)
                {
                    case 0: r.magic = 0; break;
                    case 1: r.temp = 19; break;
                    case 2: r.temp = 81; break;
                    case 3: r.hours = 0; break;
                    case 4: r.hours = 100; break;
                    case 5: r.phase = 8; break;
                    case 6: r.elapsedMs = 99u * 3600000u + 1; break;
                    case 7: break;
                }
                r.hash = recordHash(r);
                if (corruption == 7)
                    r.hash ^= 1;
                storage.seed(key, r);
                assert(!loadCycle(storage).ok && storage.writes == 0);
            }
            for (size_t length : {size_t(0), size_t(1), sizeof(Record)-1, sizeof(Record)+1})
            {
                Storage storage;
                storage.seed("record", makeRecord(60));
                storage.data[key] = std::vector<unsigned char>(length);
                assert(!loadCycle(storage).ok && storage.writes == 0);
            }
        }
        puts("PASS corrupt priority record fails closed without fallback: size, hash, magic, phase and bounds");
    }
    {
        for (int temp : {20, 39, 40, 80})
        {
            Storage debug, legacy;
            debug.seed("record-debug", makeRecord(temp));
            legacy.seed("record", makeRecord(temp));
            assert(loadCycle(debug).ok);
            assert(loadCycle(legacy).ok == (temp >= 40));
        }
        puts("PASS migration accepts 20-80 C debug and only historical 40-80 C old record");
    }
    {
        Storage storage;
        storage.seed("record-debug", makeRecord());
        storage.failWrite = true;
        assert(!loadCycle(storage).ok && !storage.isKey(CYCLE_KEY));
        storage.failWrite = false;
        assert(loadCycle(storage).ok);  // Corte antes de crear cycle: repetir migracion.
        storage.seed("record-debug", makeRecord(70));
        assert(loadCycle(storage).record.temp == 27);  // Corte tras escritura atomica.
        Storage partial;
        partial.seed("record-debug", makeRecord());
        partial.partialWrite = true;
        assert(!loadCycle(partial).ok && partial.isKey(CYCLE_KEY));
        partial.partialWrite = false;
        assert(!loadCycle(partial).ok);  // cycle incompleto bloquea, no volver al legado.
        Storage corrupt;
        corrupt.seed("record-debug", makeRecord());
        corrupt.corruptRead = true;
        assert(!loadCycle(corrupt).ok);
        Storage stale;
        stale.seed(CYCLE_KEY, makeRecord(55));
        stale.staleWrite = true;
        assert(!writeCycleRecord(stale, makeRecord(60)));
        puts("PASS migration interruption, short write, corrupt readback and false-success storage fail closed");
    }
    {
        for (Phase phase : {Phase::Preheat, Phase::Running, Phase::Done, Phase::Idle, Phase::Overheat})
        {
            for (CycleReset reason : {CycleReset::PowerOn, CycleReset::Brownout,
                                      CycleReset::External, CycleReset::Software})
            {
                assert(!recoveryBlocked(phase, reason, true));
                assert(recoveryBlocked(phase, reason, false));
            }
            for (CycleReset reason : {CycleReset::Watchdog, CycleReset::Panic, CycleReset::Other})
                assert(recoveryBlocked(phase, reason, true) == active(phase));
        }
        Oven oven;
        oven.restore(makeRecord(), 0);
        if (recoveryBlocked(oven.phase, CycleReset::Watchdog, true))
            oven.fail(Phase::SystemFault, 0);
        oven.sample(20, 10000);
        oven.tick(10000);
        assert(oven.phase == Phase::SystemFault && !oven.relay && !oven.start(10000));
        puts("PASS migration cannot bypass watchdog or unexpected reset recovery policy");
    }
    {
        // Caso del usuario: 33 C, activo, contador y restante identicos tras
        // corte o cambio de firmware. No se escribe de nuevo el default de 60 C.
        for (Phase phase : {Phase::Preheat, Phase::Running})
        {
            for (CycleReset reason : {CycleReset::PowerOn, CycleReset::Brownout,
                                      CycleReset::External, CycleReset::Software})
            {
                Storage storage;
                Oven before;
                before.temp = 33;
                before.hours = 7;
                before.phase = phase;
                before.elapsedMs = phase == Phase::Running ? 5432100 : 0;
                assert(writeCycleRecord(storage, before.record(1700000000)));
                // El binario nuevo comparte layout y namespace con el anterior.
                CycleLoad loaded = loadCycle(storage);
                assert(loaded.ok && loaded.source == CycleSource::Canonical);
                Oven after;
                after.restore(loaded.record, 0);
                assert(!recoveryBlocked(after.phase, reason, true));
                assert(after.temp == 33 && after.hours == 7 && after.phase == phase);
                assert(after.elapsedMs == before.elapsedMs);
                assert(after.duration() - after.elapsedMs == before.duration() - before.elapsedMs);
                assert(!after.relay && !after.sensorOK);
                after.tick(500);
                assert(!after.relay && after.elapsedMs == before.elapsedMs);
                after.sample(25, 1000);
                after.tick(1000);
                assert(after.phase == phase && !after.relay);
                assert(after.elapsedMs == before.elapsedMs);
                after.sample(25, 2000);
                after.tick(2000);
                assert(after.elapsedMs == before.elapsedMs + (phase == Phase::Running ? 1000 : 0));
                after.sample(25, 10000);
                after.tick(10000);
                assert(after.relay);
            }
        }
        puts("PASS 33 C active cycle preserves settings, phase, elapsed and remaining after power or firmware reset");
    }
}
