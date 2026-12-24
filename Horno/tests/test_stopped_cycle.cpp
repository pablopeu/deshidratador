#include "../RunStorage.h"
#include "../SensorRestart.h"
#include "../OtaGate.h"
#include "../OvenNetwork.h"
#include "../Outputs.h"
#include "../TelegramPolicy.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

struct Memory
{
    uint8_t bytes[RUN_BYTES]{};
    size_t length = 0;

    bool isKey(const char* key) const { return !strcmp(key, RUN_KEY) && length; }
    size_t getBytesLength(const char* key) const { return isKey(key) ? length : 0; }
    size_t getBytes(const char* key, void* out, size_t size) const
    {
        if (!isKey(key) || size != length)
            return 0;
        memcpy(out, bytes, size);
        return size;
    }
    size_t putBytes(const char* key, const void* from, size_t size)
    {
        assert(!strcmp(key, RUN_KEY) && size == RUN_BYTES);
        memcpy(bytes, from, size);
        return length = size;
    }
};

void sample(Oven& oven, uint32_t now, float temperature)
{
    oven.sample(temperature, now);
    oven.tick(now);
}

Oven makeCycle(bool combined)
{
    Oven oven;
    if (combined)
    {
        ProgramLibrary lib;
        lib.revision = 3;
        lib.slots[0] = {60, 1};
        lib.slots[1] = {50, 2};
        lib.programs[0].count = 2;
        lib.programs[0].slots[1] = 1;
        assert(oven.selectProgram(lib, 0, 0));
    }
    else
        assert(oven.setHours(16, 0));
    sample(oven, 1000, 60);
    assert(oven.start(1000));
    if (combined)
    {
        oven.elapsedMs = oven.duration() - 1000;
        sample(oven, 2000, 60);
        assert(oven.phase == Phase::Preheat && oven.program.index == 1 && oven.stepPending);
        oven.dirty = oven.stepPending = false; // Barrera del paso ya verificada.
        sample(oven, 3000, 50);
    }
    assert(oven.phase == Phase::Running);
    oven.elapsedMs = 3300100;
    return oven;
}

int main()
{
    assert(telegramResumeStopped("/resumir") && telegramResumeStopped("Resumir"));
    assert(!telegramResumeStopped("/resumir 1") && !telegramResumeStopped("Resumir ciclo") &&
           !telegramResumeStopped(nullptr));
    assert(remoteActionAllowed(Action::ResumeStopped));

    for (bool combined : {false, true})
    {
        Oven oven = makeCycle(combined);
        const ProgramRun original = oven.program;
        const uint32_t elapsed = oven.elapsedMs;
        assert(oven.stop(3500));
        assert(oven.phase == Phase::Idle && !oven.relay && oven.elapsedMs == elapsed);
        assert(!oven.stop(3600) && oven.stoppedPhase == Phase::Running);

        Memory store;
        assert(writeRun(store, runRecord(oven, 0)));
        unsigned formatOffset = 4;
        assert(binaryGet(store.bytes, formatOffset) == RUN_STOPPED_FORMAT);
        RunRecord saved;
        CycleLoad source;
        assert(loadRun(store, saved, source) && saved.stoppedPhase == (uint32_t)Phase::Running);
        assert(saved.suspendedPhase == 0 && storedPhaseForRecovery(saved, source) == Phase::Idle);
        Oven reboot;
        restoreRun(reboot, saved, 0);
        sample(reboot, 1000, 40);
        assert(reboot.phase == Phase::Idle && reboot.elapsedMs == elapsed);
        assert(!requestedOutputs(reboot, 1000, true, true, false).heater);
        OtaGate gate;
        gate.giveControl();
        bool blockedDuringSave = false;
        const auto reserve = [&]() { return gate.takeControl(); };
        const auto save = [&]()
        {
            blockedDuringSave = !requestedOutputs(reboot, 5000, true, true, false).heater;
            return writeRun(store, runRecord(reboot, 0));
        };
        assert(gate.takeOta());
        assert(restartStoppedCycle(reboot, 1000, true, reserve, save) == SensorRestartResult::Interlocked);
        gate.giveOta();
        assert(restartStoppedCycle(reboot, 5000, true, reserve, save) == SensorRestartResult::SensorNotReady);
        sample(reboot, 5000, 40);
        assert(restartStoppedCycle(reboot, 5000, true, reserve, save) == SensorRestartResult::Started);
        assert(blockedDuringSave && reboot.elapsedMs == elapsed && reboot.phase == Phase::Running);
        assert(reboot.program.serial == original.serial && reboot.program.index == original.index);
        assert(!memcmp(reboot.program.steps, original.steps, sizeof(original.steps)));
        assert(!reboot.relay && !gate.takeOta());
        formatOffset = 4;
        assert(binaryGet(store.bytes, formatOffset) == RUN_FORMAT);
        reboot.dirty = false;
        sample(reboot, 6000, 40);
        assert(reboot.elapsedMs == elapsed + 1000);
        assert(restartStoppedCycle(reboot, 6000, true, reserve, save) == SensorRestartResult::NoSuspendedCycle);
    }
    puts("PASS stopped manual/program cycle survives a reboot and resumes the same timer and frozen step");

    Oven paused = makeCycle(false);
    sample(paused, 4000, NAN);
    assert(paused.sensorObserving() && paused.stop(4100));
    assert(!paused.sensorObserving() && paused.stoppedPhase == Phase::Running);
    assert(validRunRecord(runRecord(paused, 0)));
    sample(paused, 5000, 55);
    sample(paused, 6000, 55);
    assert(!paused.resumeStoppedCycle(6000));
    sample(paused, 7000, 55);
    assert(paused.resumeStoppedCycle(7000));
    assert(paused.phase == Phase::Running && !active(paused.stoppedPhase));
    puts("PASS stopping during a sensor interruption disables automatic restart and requires stability for /resumir");

    Oven failed = makeCycle(false);
    assert(failed.stop(3500));
    assert(restartStoppedCycle(failed, 3500, true, [] { return true; }, [] { return false; }) ==
           SensorRestartResult::StorageFailed);
    assert(failed.phase == Phase::StorageFault && !failed.relay && !active(failed.stoppedPhase));
    Oven fresh = makeCycle(false);
    assert(fresh.stop(3500) && fresh.start(3500));
    assert(fresh.elapsedMs == 0 && !active(fresh.stoppedPhase));
    Oven edited = makeCycle(false);
    assert(edited.stop(3500) && edited.setHours(17, 3600) && !active(edited.stoppedPhase));

    Oven preheat;
    sample(preheat, 1000, 40);
    assert(preheat.start(1000) && preheat.stop(1500) && preheat.resumeStoppedCycle(2000));
    assert(preheat.phase == Phase::Preheat && preheat.elapsedMs == 0);

    RunRecord invalid = runRecord(makeCycle(false), 0);
    invalid.stoppedPhase = (uint32_t)Phase::Running;
    assert(!validRunRecord(invalid));  // Un permiso voluntario no puede coexistir con una fase activa.
    puts("PASS resume honors OTA, stale readings, save failure and separates new Start and edits");
}
