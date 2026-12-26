#include "../Oven.h"
#include "../Outputs.h"
#include "../OtaGate.h"
#include "../RunStorage.h"
#include "../SensorRestart.h"
#include <cassert>
#include <cstdio>
#include <cstring>

struct Memory
{
    uint8_t bytes[RUN_BYTES]{};
    size_t length = 0;
    bool fail = false;
    bool isKey(const char*) { return length != 0; }
    size_t getBytesLength(const char*) { return length; }
    size_t getBytes(const char*, void* out, size_t size)
    {
        if (length != size)
            return 0;
        memcpy(out, bytes, size);
        return size;
    }
    size_t putBytes(const char*, const void* in, size_t size)
    {
        if (fail)
            return 0;
        memcpy(bytes, in, size);
        return length = size;
    }
};

static void sample(Oven& oven, uint32_t now, float temperature)
{
    oven.sample(temperature, now);
    oven.tick(now);
}

static Oven idleOven()
{
    Oven oven;
    oven.begin(0);
    sample(oven, 0, 25);
    oven.dirty = false;
    return oven;
}

int main()
{
    // Parado: lectura invalida, confirmacion de tres lecturas estables y vuelta a Idle.
    Oven idle = idleOven();
    sample(idle, 1000, NAN);
    assert(idle.phase == Phase::SensorFault && !idle.sensorObserving() && !idle.relay);
    OtaGate gate;  // Arranca reservado por Control, igual que durante el enfriamiento.
    Memory memory;
    bool outputsOffDuringSave = false, clear = true;  // clear: sin OTA en curso.
    const auto save = [&]() {
        const Outputs out = requestedOutputs(idle, 2000, true, true, false);
        outputsOffDuringSave = !out.heater && !out.fan;
        return writeRun(memory, runRecord(idle, 0));
    };
    sample(idle, 2000, 40);
    sample(idle, 3000, 40);
    assert(!idle.sensorRestartReady(3000) && !idle.recoverIdleSensor(3000));
    assert(recoverIdleSensorAutomatically(idle, 3000, true, [&]() { return clear; }, save) ==
           SensorRestartResult::SensorNotReady);
    // OTA en curso: no recupera y conserva la falla.
    sample(idle, 4000, 40);
    assert(idle.sensorRestartReady(4000) && idle.phase == Phase::SensorFault);
    clear = false;
    assert(recoverIdleSensorAutomatically(idle, 4000, true, [&]() { return clear; }, save) ==
           SensorRestartResult::Interlocked);
    assert(idle.phase == Phase::SensorFault);
    clear = true;
    // Hardware no sano tampoco.
    assert(recoverIdleSensorAutomatically(idle, 4000, false, [&]() { return clear; }, save) ==
           SensorRestartResult::Interlocked);
    assert(idle.phase == Phase::SensorFault && memory.length == 0);
    // Una invalidacion reinicia la confirmacion.
    sample(idle, 4500, NAN);
    sample(idle, 5000, 40);
    sample(idle, 6000, 40);
    assert(!idle.sensorRestartReady(6000));
    sample(idle, 7000, 40);
    assert(idle.sensorRestartReady(7000));
    // La reserva sigue en poder del control: no hace falta tomarla para volver a PARADO.
    assert(recoverIdleSensorAutomatically(idle, 7000, true, [&]() { return clear; }, save) ==
           SensorRestartResult::Reset);
    assert(idle.phase == Phase::Idle && outputsOffDuringSave && memory.length == RUN_BYTES);
    RunRecord stored;
    CycleLoad loaded;
    assert(loadRun(memory, stored, loaded) && stored.cycle.phase == (uint32_t)Phase::Idle);
    assert(!idle.relay && !idle.ventilation.cooling());
    assert(!requestedOutputs(idle, 8000, true, true, false).heater);
    assert(!gate.takeOta());  // El control conserva la reserva hasta liberarla.
    gate.giveControl();
    puts("PASS idle sensor fault returns to Idle after stable readings and verified save");

    // Si falla el guardado queda StorageFault, con las salidas apagadas.
    Oven badSave = idleOven();
    sample(badSave, 1000, NAN);
    sample(badSave, 2000, 40);
    sample(badSave, 3000, 40);
    sample(badSave, 4000, 40);
    Memory broken;
    broken.fail = true;
    const auto saveBroken = [&]() { return writeRun(broken, runRecord(badSave, 0)); };
    assert(recoverIdleSensorAutomatically(badSave, 4000, true, []() { return true; },
                                          saveBroken) == SensorRestartResult::StorageFailed);
    assert(badSave.phase == Phase::StorageFault && !badSave.relay);
    puts("PASS failed verified save keeps outputs off and blocks with StorageFault");

    // Con una parada voluntaria guardada: vuelve a PARADO y la parada sigue disponible.
    Oven stopped;
    stopped.begin(0);
    sample(stopped, 0, 60);
    assert(stopped.start(1000));
    sample(stopped, 2000, 60);
    assert(stopped.phase == Phase::Running);
    stopped.elapsedMs = 3600000;
    assert(stopped.stop(2500) && stopped.stoppedPhase == Phase::Running);
    stopped.dirty = false;
    sample(stopped, 4000, NAN);
    assert(stopped.phase == Phase::SensorFault && stopped.stoppedPhase == Phase::Running);
    sample(stopped, 5000, 60);
    sample(stopped, 6000, 60);
    sample(stopped, 7000, 60);
    Memory savedStop;
    const auto saveStop = [&]() { return writeRun(savedStop, runRecord(stopped, 0)); };
    assert(recoverIdleSensorAutomatically(stopped, 7000, true, []() { return true; },
                                          saveStop) == SensorRestartResult::Reset);
    assert(stopped.phase == Phase::Idle && stopped.stoppedPhase == Phase::Running &&
           stopped.elapsedMs == 3600000);
    unsigned formatOffset = 4;
    assert(binaryGet(savedStop.bytes, formatOffset) == RUN_STOPPED_FORMAT);
    assert(stopped.resumeStoppedCycle(7000));
    assert(stopped.phase == Phase::Running && stopped.elapsedMs == 3600000);
    puts("PASS idle recovery preserves a saved voluntary stop and /resumir still works");

    // Finalizado con enfriamiento: la falla no lo convierte en ciclo; el ventilador sigue acotado.
    Oven done;
    done.begin(0);
    sample(done, 0, 60);
    assert(done.start(1000));
    sample(done, 2000, 60);
    done.elapsedMs = done.duration() - 1000;
    done.lastTick = 2000;
    sample(done, 3000, 60);
    assert(done.phase == Phase::Done && done.ventilation.cooling());
    done.dirty = false;
    sample(done, 4000, NAN);
    assert(done.phase == Phase::SensorFault && done.ventilation.cooling());
    const Outputs cooling = requestedOutputs(done, 4000, true, true, false);
    assert(cooling.fan && !cooling.heater);
    sample(done, 5000, 30);
    sample(done, 6000, 30);
    sample(done, 7000, 30);
    // El control conserva la reserva durante el enfriamiento: aun asi recupera de inmediato.
    OtaGate gate4;
    assert(recoverIdleSensorAutomatically(done, 7000, true, []() { return true; },
                                          []() { return true; }) == SensorRestartResult::Reset);
    assert(done.phase == Phase::Idle && done.ventilation.cooling());
    assert(!gate4.takeOta());
    const Outputs keeping = requestedOutputs(done, 7000, true, true, false);
    assert(keeping.fan && !keeping.heater);
    assert(done.elapsedMs == done.duration());
    puts("PASS sensor fault during cooldown returns to Idle keeping the bounded fan and no heat");

    // Con ciclo suspendido manda la reanudacion del ciclo, no esta recuperacion.
    Oven running;
    running.begin(0);
    sample(running, 0, 60);
    assert(running.start(1000));
    sample(running, 2000, 60);
    running.elapsedMs = 60000;
    sample(running, 3000, NAN);
    assert(running.sensorObserving() && running.suspendedPhase == Phase::Running);
    sample(running, 4000, 60);
    sample(running, 5000, 60);
    sample(running, 6000, 60);
    assert(running.sensorRestartReady(6000) && !running.recoverIdleSensor(6000));
    assert(recoverIdleSensorAutomatically(running, 6000, true, []() { return true; },
                                          []() { return true; }) ==
           SensorRestartResult::SensorNotReady);
    assert(running.phase == Phase::SensorFault && running.suspendedPhase == Phase::Running);
    puts("PASS suspended cycle keeps the cycle resume path and is never cleared as idle");

    // Sobretemperatura y fallas de memoria/sistema no se recuperan solas.
    Oven hot = idleOven();
    sample(hot, 1000, 86);
    assert(hot.phase == Phase::Overheat && !hot.recoverIdleSensor(1000));
    sample(hot, 2000, 40);
    sample(hot, 3000, 40);
    sample(hot, 4000, 40);
    assert(hot.phase == Phase::Overheat);
    puts("PASS overheat stays latched for local RESET");

    // Reinicio con SensorFault guardado, sin ciclo suspendido: recupera solo tras confirmar.
    Oven original = idleOven();
    sample(original, 1000, NAN);
    const RunRecord fault = runRecord(original, 0);
    assert(validRunRecord(fault) && fault.cycle.phase == (uint32_t)Phase::SensorFault);
    Oven reboot;
    reboot.begin(0);
    restoreRun(reboot, fault, 5000);
    assert(reboot.phase == Phase::SensorFault && !reboot.sensorObserving());
    sample(reboot, 6000, 30);
    sample(reboot, 7000, 30);
    assert(!reboot.sensorRestartReady(7000));
    sample(reboot, 8000, 30);
    assert(reboot.sensorRestartReady(8000));
    assert(recoverIdleSensorAutomatically(reboot, 8000, true, []() { return true; },
                                          []() { return true; }) == SensorRestartResult::Reset);
    assert(reboot.phase == Phase::Idle && !reboot.relay);
    puts("PASS restored idle SensorFault recovers automatically after fresh stable readings");

    // Aviso de falla de sensor sin ciclo: silencioso si se recupera pronto, salvo con /debug.
    IdleFaultNotice notice;
    assert(!notice.active() && !notice.due(1000, false) && !notice.due(1000, true));
    notice.enter(1000);
    assert(notice.active() && !notice.due(60999, false));
    // Recupera antes del minuto: no se aviso y la recuperacion tampoco se anuncia.
    assert(!notice.leave() && !notice.active());
    notice.enter(1000);
    assert(notice.due(61000, false) && !notice.due(61001, false) && notice.reportedAlready());
    assert(notice.leave() && !notice.reportedAlready());  // Si se aviso, tambien al volver.
    // Con /debug se informa al entrar, y por lo tanto tambien al volver.
    notice.enter(5000);
    assert(notice.due(5000, true) && !notice.due(5001, true));
    assert(notice.leave());
    // Una falla larga: se informa recien al cumplirse el minuto y solo una vez.
    notice.enter(2000);
    assert(!notice.due(61999, false) && notice.due(62000, false) && !notice.due(3600000, false));
    assert(notice.leave());
    // Desborde de millis dentro del plazo de gracia.
    notice.enter(0xffffff00u);
    assert(!notice.due(59743u, false) && notice.due(59744u, false));
    assert(notice.leave());
    puts("PASS idle sensor fault notice stays silent under a minute without /debug and is "
         "announced once otherwise");
    return 0;
}
