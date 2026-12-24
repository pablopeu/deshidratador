#include "../SensorRestart.h"
#include "../RunStorage.h"
#include "../OtaGate.h"
#include "../OvenNetwork.h"
#include "../TelegramPolicy.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

// Doble de Preferences: falla, escritura parcial, lectura corrupta o falso exito.
struct Memory
{
    uint8_t bytes[RUN_BYTES]{};
    size_t length = 0;
    unsigned writes = 0, failOn = 0;
    int failure = 0;
    size_t getBytesLength(const char*)
    {
        return length;
    }
    size_t getBytes(const char*, void* out, size_t size)
    {
        if (size != length)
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
    OtaGate gate;
    Memory memory;
    SensorRecoveryNotice notice;
    bool physical = false, healthy = true;
    unsigned notices = 0, autoResumes = 0;
    SensorRestartResult result = SensorRestartResult::SensorNotReady;
    uint32_t base;
    Bench(bool combined = false, uint32_t start = 10000) : base(start)
    {
        oven.begin(start - 10000);
        oven.sample(40, start);
        if (combined)
        {
            ProgramLibrary library;
            library.revision = 3;
            library.slots[0] = {60, 8};
            library.slots[1] = {50, 9};
            library.programs[0].count = 3;
            library.programs[0].slots[1] = 1;
            assert(oven.selectProgram(library, 0, start));
        }
        assert(oven.start(start));
        oven.phase = Phase::Running;
        oven.elapsedMs = 7u * 3600000u;
        if (combined)
            oven.program.index = 2;
        oven.output(true, start);
        physical = true;
        at(start + 1000, NAN);
        assert(oven.phase == Phase::SensorFault && !physical && oven.sensorObserving());
        assert(memory.writes == 1);
    }
    bool save(uint32_t now)
    {
        assert(!physical);
        const bool ok = writeRun(memory, runRecord(oven, 0));
        if (ok)
            oven.dirty = oven.stepPending = false;
        else
        {
            healthy = false;
            oven.fail(Phase::StorageFault, now);
        }
        return ok;
    }
    void reconcile(uint32_t now)
    {
        if (!oven.relay)
            physical = false;
        if (oven.dirty)
            save(now);
        result = recoverSensorAutomatically(oven, now, healthy,
            [this]() { return gate.takeControl(); }, [this, now]()
            {
                assert(!gate.takeOta());
                return save(now);
            });
        if (result == SensorRestartResult::Started)
            ++autoResumes;
        physical = healthy && oven.relay && oven.fresh(now) && active(oven.phase);
        if (!active(oven.phase) && !physical)
            gate.giveControl();
        if (notice.poll(oven, now))
            ++notices;
    }
    void at(uint32_t now, float t)
    {
        oven.sample(t, now);
        oven.tick(now);
        reconcile(now);
    }
    SensorRestartResult reset(uint32_t now)
    {
        return resetSensorFault(oven, now, healthy,
            [this]() { return gate.takeControl(); }, [this, now]() { return save(now); });
    }
};

int main()
{
    for (bool combined : {false, true})
    {
        Bench bench(combined);
        const auto original = bench.oven.program;
        for (uint32_t now : {12000u, 13000u})
        {
            bench.at(now, 40);
            assert(bench.autoResumes == 0 && !bench.physical && bench.notices == 0);
        }
        bench.at(14000, 40);
        assert(bench.result == SensorRestartResult::Started && bench.autoResumes == 1);
        assert(bench.oven.phase == Phase::Running && !bench.oven.sensorObserving());
        assert(bench.oven.cycleFaults.sensor == 1);
        assert(bench.oven.elapsedMs == 7u * 3600000u && bench.memory.writes == 2);
        assert(bench.oven.program.index == original.index && bench.oven.program.serial == original.serial);
        assert(!memcmp(bench.oven.program.steps, original.steps, sizeof(original.steps)));
        RunRecord saved;
        assert(decodeRun(bench.memory.bytes, saved) && saved.suspendedPhase == 0);
        assert(saved.cycle.elapsedMs == 7u * 3600000u && saved.program.index == original.index);
        assert(bench.oven.duration() - bench.oven.elapsedMs == 3600000u && !bench.gate.takeOta());
        for (uint32_t now = 15000; now <= 20000; now += 1000)
        {
            bench.at(now, 40);
            assert(!bench.physical);
        }
        bench.at(21000, 40);
        assert(bench.physical && bench.autoResumes == 1);
    }
    puts("PASS automatic resume preserves seven of eight hours and frozen step, saves before GPIO, excludes OTA and keeps ten-second OFF lockout");

    for (uint32_t outage : {30000u, 3600000u})
    {
        Bench bench(true);
        const uint32_t recovered = 11000 + outage;
        bench.at(recovered - 1000, NAN);
        assert(bench.oven.sensorObserving() && !bench.physical && bench.notices == 0);
        bench.at(recovered, 40);
        bench.at(recovered + 1000, 40);
        assert(!bench.autoResumes && !bench.physical);
        bench.at(recovered + 2000, 40);
        assert(bench.autoResumes == 1 && bench.notices == 0);
        assert(bench.oven.elapsedMs == 7u * 3600000u && bench.oven.program.index == 2);
        assert(bench.oven.cycleFaults.sensor == 1);
    }
    puts("PASS automatic resume after 30 seconds or one hour preserves the cycle and sends no recovery notice");

    Bench flaky;
    flaky.at(42000, 40);
    flaky.at(43000, NAN);
    flaky.at(44000, 40);
    flaky.at(45000, 40);
    assert(!flaky.autoResumes && !flaky.physical);
    flaky.at(46000, 40);
    assert(flaky.autoResumes == 1 && flaky.notices == 0 && flaky.oven.cycleFaults.sensor == 1);
    puts("PASS intermittent invalid readings reset confirmation without cancelling automatic recovery");

    Bench stale;
    stale.oven.phase = Phase::Running;
    stale.oven.sensorOK = true;
    stale.oven.actual = 40;
    stale.oven.lastSample = 10000;
    stale.oven.tick(40001);
    stale.reconcile(40001);
    assert(stale.oven.sensorObserving());
    stale.at(41000, 40);
    stale.at(42000, 40);
    stale.at(43000, 40);
    assert(stale.autoResumes == 1 && stale.notices == 0);
    puts("PASS stale reading stops heat and permits recovery only after fresh stable samples");

    Bench ota;
    assert(ota.gate.takeOta());
    ota.at(12000, 40);
    ota.at(13000, 40);
    ota.at(14000, 40);
    assert(ota.result == SensorRestartResult::Interlocked && !ota.physical && !ota.autoResumes);
    ota.at(16000, 40);
    ota.gate.giveOta();
    ota.at(17000, 40);
    assert(ota.autoResumes == 1 && ota.notices == 0);
    for (bool reset : {false, true})
        for (int failure : {1, 2, 3, 4})
        {
            Bench bench;
            if (reset)
            {
                assert(bench.oven.stop(11500));
                bench.reconcile(11500);
            }
            bench.memory.failOn = bench.memory.writes + 1;
            bench.memory.failure = failure;
            bench.at(12000, 40);
            bench.at(13000, 40);
            bench.at(14000, 40);
            const auto result = reset ? bench.reset(14000) : bench.result;
            assert(result == SensorRestartResult::StorageFailed && !bench.physical);
            assert(bench.oven.phase == Phase::StorageFault && !bench.oven.sensorObserving());
        }
    puts("PASS OTA blocks resumption; automatic resume and remote reset fail OFF on failed/partial/stale/corrupt writes");

    Bench stop;
    assert(stop.oven.stop(11500));
    stop.reconcile(11500);
    stop.at(12000, 40);
    stop.at(13000, 40);
    stop.at(14000, 40);
    assert(!stop.autoResumes && stop.oven.suspendedPhase == Phase::Idle);
    assert(stop.reset(14000) == SensorRestartResult::Reset);
    assert(stop.oven.phase == Phase::Idle && stop.oven.elapsedMs == 7u * 3600000u);
    stop.gate.giveControl();
    assert(stop.oven.start(14000) && stop.oven.elapsedMs == 0);
    puts("PASS Stop cancels suspended/automatic resume; explicit sensor reset leaves Idle and only a later Start resets the counter");

    for (bool cooling : {false, true})
    {
        Bench waiting(cooling);
        waiting.oven.elapsedMs = 0;
        waiting.oven.suspendedPhase = Phase::Preheat;
        waiting.oven.program.wait = cooling ? 2 : 0;
        for (uint32_t now : {12000u, 13000u, 14000u})
            waiting.at(now, cooling ? 70 : 40);
        assert(waiting.autoResumes == 1 && waiting.oven.phase == Phase::Preheat);
        assert(waiting.oven.elapsedMs == 0 && waiting.oven.program.wait == (cooling ? 2u : 0u));
        assert(!waiting.physical);
        waiting.at(15000, 60);
        assert(waiting.oven.phase == Phase::Running && waiting.oven.elapsedMs == 0);
    }
    for (float bad : {83.0f, 85.0f, -127.0f, NAN})
    {
        Bench badSensor;
        badSensor.at(12000, 40);
        badSensor.at(13000, 40);
        badSensor.at(14000, bad);
        assert(!badSensor.autoResumes && !badSensor.physical);
        assert(badSensor.reset(14000) == SensorRestartResult::SensorNotReady);
    }
    Bench unhealthy;
    unhealthy.healthy = false;
    unhealthy.at(12000, 40);
    unhealthy.at(13000, 40);
    unhealthy.at(14000, 40);
    assert(!unhealthy.autoResumes && !unhealthy.physical);
    assert(unhealthy.reset(14000) == SensorRestartResult::Interlocked);
    puts("PASS automatic preheat preserves heating/cooling direction; invalid/83/85 C and unhealthy hardware block automatic and remote actions");

    Bench reboot(true);
    RunRecord saved;
    assert(decodeRun(reboot.memory.bytes, saved));
    restoreRun(reboot.oven, saved, 0);
    reboot.at(1000, 40);
    reboot.at(2000, 40);
    reboot.at(3000, 40);
    assert(reboot.autoResumes == 1 && reboot.notices == 0 && reboot.oven.phase == Phase::Running);
    assert(reboot.oven.program.index == 2 && reboot.oven.elapsedMs == 7u * 3600000u);
    assert(reboot.oven.cycleFaults.sensor == 1);

    Bench abnormal(true);
    restoreRun(abnormal.oven, saved, 0);
    CycleLoad source;
    if (recoveryBlocked(storedPhaseForRecovery(saved, source), CycleReset::Watchdog, true))
        abnormal.oven.fail(Phase::SystemFault, 0);
    abnormal.at(1000, 40);
    abnormal.at(2000, 40);
    abnormal.at(3000, 40);
    assert(!abnormal.autoResumes && !abnormal.physical && abnormal.oven.phase == Phase::SystemFault);
    Bench resetProgram(true);
    assert(resetProgram.oven.stop(11500));
    resetProgram.at(12000, 40);
    resetProgram.at(13000, 40);
    resetProgram.at(14000, 40);
    assert(resetProgram.reset(14000) == SensorRestartResult::Reset);
    assert(resetProgram.oven.phase == Phase::Idle && resetProgram.oven.program.index == 2);
    assert(resetProgram.oven.start(14000));
    assert(resetProgram.oven.program.index == 0 && resetProgram.oven.elapsedMs == 0);

    Bench wrap(false, 0xfffffc00u);
    wrap.at(wrap.base + 2000, 40);
    wrap.at(wrap.base + 3000, 40);
    wrap.at(wrap.base + 4000, 40);
    assert(wrap.autoResumes == 1 && wrap.oven.elapsedMs == 7u * 3600000u);
    puts("PASS normal reboot resumes a saved sensor interruption; watchdog blocks; fresh confirmation handles millis rollover");

    for (Phase phase : {Phase::Idle, Phase::Preheat, Phase::Running, Phase::Done,
                        Phase::Overheat, Phase::StorageFault, Phase::SystemFault})
    {
        Bench bench;
        bench.oven.phase = phase;
        bench.at(12000, 40);
        bench.at(13000, 40);
        bench.at(14000, 40);
        assert(bench.reset(14000) == SensorRestartResult::SensorNotReady);
    }
    Bench unknown;
    unknown.oven.suspendedPhase = Phase::Idle;
    unknown.at(12000, 40);
    unknown.at(13000, 40);
    unknown.at(14000, 40);
    assert(unknown.reset(14000) == SensorRestartResult::Reset && unknown.oven.phase == Phase::Idle);
    assert(telegramScreenReset("/pantalla") && !telegramScreenReset("/pantalla ahora") &&
           !telegramScreenReset(nullptr));
    assert(remoteActionAllowed(Action::ResetDisplay));
    assert(remoteActionAllowed(Action::ResetSensorFault) && !remoteActionAllowed(Action::Acknowledge));
    assert(telegramSensorReset("/reset_sensor") && !telegramSensorReset("/reset"));
    assert(!telegramSensorReset("/reset_sensor ahora") && !telegramSensorReset(nullptr));
    puts("PASS unknown origin supports explicit remote sensor reset; no other phase/fault or generic reset enters the remote allowlist");
}
