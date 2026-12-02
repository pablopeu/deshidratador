#include "../SensorRestart.h"
#include "../RunStorage.h"
#include "../OtaGate.h"
#include "../OvenNetwork.h"
#include "../TelegramPolicy.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

struct Memory
{
    uint8_t bytes[RUN_BYTES]{};
    size_t length = 0;
    unsigned writes = 0, failOn = 0;
    int failure = 0;
    bool isKey(const char*)
    {
        return length != 0;
    }
    size_t getBytesLength(const char*)
    {
        return length;
    }
    size_t getBytes(const char*, void* out, size_t size)
    {
        if (length != size)
            return 0;
        memcpy(out, bytes, size);
        if (writes == failOn && failure == 3)
            ((uint8_t*)out)[0] ^= 1;
        return size;
    }
    size_t putBytes(const char*, const void* in, size_t size)
    {
        ++writes;
        if (writes == failOn && failure == 1)
            return 0;
        if (writes == failOn && failure == 4)
            return size;
        length = writes == failOn && failure == 2 ? size - 1 : size;
        memcpy(bytes, in, length);
        return length;
    }
};

struct Bench
{
    Oven oven;
    ProgramLibrary library;
    OtaGate gate;
    Memory memory;
    std::vector<Phase> saves;
    bool hardwareOK = true, physical = false;
    Bench(bool combined = false)
    {
        gate.giveControl();
        oven.begin(0);
        oven.sample(40, 0);
        if (combined)
        {
            library.revision = 4;
            library.slots[0] = {80, 2};
            library.slots[1] = {50, 3};
            library.programs[0].count = 4;
            const uint32_t ids[] = {0, 1, 0, 1};
            memcpy(library.programs[0].slots, ids, sizeof(ids));
            assert(oven.selectProgram(library, 0, 0));
        }
        assert(oven.start(0));
        oven.phase = Phase::Running;
        oven.elapsedMs = 123000;
        if (combined)
            oven.program.index = 2;
        oven.output(true, 10000);
        oven.sample(NAN, 11000);
        oven.tick(11000);
        assert(oven.phase == Phase::SensorFault && !oven.relay);
        assert(writeRun(memory, runRecord(oven, 0)));
    }
    void sample(uint32_t now, float t = 40)
    {
        oven.sample(t, now);
        oven.tick(now);
    }
    void recover()
    {
        sample(12000);
        sample(13000);
        sample(14000);
        assert(oven.sensorRestartReady(14000));
    }
    SensorRestartResult restart(uint32_t now = 14000)
    {
        return restartSensorCycle(oven, library, now, hardwareOK,
            [this]() { return gate.takeControl(); },
            [this]()
            {
                assert(!physical && !gate.takeOta());
                saves.push_back(oven.phase);
                const bool ok = writeRun(memory, runRecord(oven, 0));
                if (ok)
                    oven.dirty = false;
                return ok;
            });
    }
};

int main()
{
    Bench stable;
    SensorRecoveryNotice notice;
    assert(!notice.poll(stable.oven, 11000));
    stable.sample(12000);
    stable.sample(13000);
    assert(!stable.oven.sensorRestartReady(13000));
    stable.sample(14000);
    assert(stable.oven.phase == Phase::SensorFault && !stable.oven.relay);
    assert(notice.poll(stable.oven, 14000));
    for (int i = 0; i < 100; ++i)
        assert(!notice.poll(stable.oven, 14000));
    stable.sample(15000, NAN);
    stable.sample(16000);
    stable.sample(17000);
    stable.sample(18000);
    assert(stable.oven.sensorRestartReady(18000) && !notice.poll(stable.oven, 18000));
    puts("PASS sensor remains monitored while latched; three stable readings notify once and never auto-start");

    for (bool combined : {false, true})
    {
        Bench bench(combined);
        bench.recover();
        const auto steps = bench.oven.program;
        assert(bench.restart() == SensorRestartResult::Started);
        assert(bench.saves.size() == 2 && bench.saves[0] == Phase::Idle && active(bench.saves[1]));
        assert(bench.oven.elapsedMs == 0 && bench.oven.program.index == 0);
        assert(!bench.oven.relay && !bench.physical && !bench.gate.takeOta());
        assert(!memcmp(steps.steps, bench.oven.program.steps, sizeof(steps.steps)));
        RunRecord restored;
        assert(decodeRun(bench.memory.bytes, restored) && active((Phase)restored.cycle.phase));
        const auto writes = bench.memory.writes;
        assert(bench.restart() == SensorRestartResult::SensorNotReady);
        assert(bench.memory.writes == writes);
        for (uint32_t now = 15000; now <= 20000; now += 1000)
        {
            bench.sample(now);
            assert(!bench.oven.relay);
        }
        bench.sample(21000);
        assert(bench.oven.relay);
    }
    puts("PASS explicit restart persists Idle then new cycle, resets time/step, preserves recipes, excludes OTA and keeps ten-second lockout");

    for (unsigned stage : {2u, 3u})
        for (int failure : {1, 2, 3, 4})
        {
            Bench bench;
            bench.recover();
            bench.memory.failOn = stage;
            bench.memory.failure = failure;
            assert(bench.restart() == SensorRestartResult::StorageFailed);
            assert(bench.oven.phase == Phase::StorageFault && !bench.oven.relay && !bench.physical);
        }
    puts("PASS both verified saves fail OFF on failed/partial/stale/corrupt readback writes");

    Bench ota;
    ota.recover();
    assert(ota.gate.takeOta());
    assert(ota.restart() == SensorRestartResult::Interlocked);
    assert(ota.oven.phase == Phase::SensorFault && ota.saves.empty());
    Bench hardware;
    hardware.recover();
    hardware.hardwareOK = false;
    assert(hardware.restart() == SensorRestartResult::Interlocked && hardware.saves.empty());
    Bench changed(true);
    changed.recover();
    ++changed.library.revision;
    assert(changed.restart() == SensorRestartResult::ProgramChanged);
    assert(changed.oven.phase == Phase::SensorFault && changed.saves.empty());
    puts("PASS OTA, unhealthy hardware and changed library reject before clearing the fault or writing");

    for (float bad : {83.0f, 84.9f, -127.0f, std::numeric_limits<float>::quiet_NaN()})
    {
        Bench bench;
        bench.recover();
        bench.sample(15000, bad);
        assert(!bench.oven.sensorRestartReady(15000));
        assert(bench.restart(15000) == SensorRestartResult::SensorNotReady);
    }
    Bench hot;
    hot.recover();
    hot.sample(15000, 85);
    assert(hot.oven.phase == Phase::Overheat);
    hot.sample(16000);
    hot.sample(17000);
    hot.sample(18000);
    assert(hot.restart(18000) == SensorRestartResult::SensorNotReady);
    assert(hot.oven.acknowledge(18000) && hot.oven.phase == Phase::Idle);
    Bench stale;
    stale.recover();
    stale.oven.tick(17001);
    assert(!stale.oven.sensorRestartReady(17001));
    stale.sample(18000);
    assert(!stale.oven.sensorRestartReady(18000));
    puts("PASS fresh/stable/below-83 requirement; any 85 C promotes overheat and prevents remote restart");

    Oven rollover;
    rollover.begin(0xfffff000u);
    rollover.sample(NAN, 0xfffff000u);
    for (uint32_t now : {0xfffffc00u, uint32_t(0xfffffc00u + 1000u), uint32_t(0xfffffc00u + 2000u)})
        rollover.sample(40, now);
    assert(rollover.sensorRestartReady(uint32_t(0xfffffc00u + 2000u)));
    Oven fast;
    fast.sample(NAN, 0);
    for (uint32_t now : {1u, 2u, 3u})
        fast.sample(40, now);
    assert(!fast.sensorRestartReady(2001));
    assert(remoteActionAllowed(Action::RestartSensorCycle));
    assert(!remoteActionAllowed(Action::Acknowledge) && !remoteActionAllowed(Action::PortalOn));
    assert(telegramSensorRestart("/reiniciar") && telegramSensorRestart("Reiniciar ciclo"));
    assert(!telegramSensorRestart("/reset") && !telegramSensorRestart("/reiniciar ahora"));
    assert(!telegramSensorRestart(nullptr));
    assert(!telegramAuthorized(100, 100, 101) && !telegramFresh(1800000000, 1799999909));
    puts("PASS rollover, rapid duplicate samples, explicit restart parser, remote allowlist and Telegram authorization/freshness");

    Bench saved;
    saved.recover();
    Oven restored;
    restored.restore(saved.oven.record(0), 0);
    assert(restored.phase == Phase::SensorFault && !restored.sensorRestartReady(0));
    restored.sample(40, 1000);
    restored.sample(40, 2000);
    assert(!restored.sensorRestartReady(2000));
    restored.sample(40, 3000);
    assert(restored.sensorRestartReady(3000));
    for (Phase phase : {Phase::Idle, Phase::Preheat, Phase::Running, Phase::Done,
                        Phase::Overheat, Phase::StorageFault, Phase::SystemFault})
    {
        saved.oven.phase = phase;
        assert(saved.restart() == SensorRestartResult::SensorNotReady);
        assert(saved.saves.empty());
    }
    puts("PASS reboot requires new stable conversions; restart never acknowledges non-sensor phases/faults");
}
