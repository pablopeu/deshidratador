#include "../Outputs.h"
#include "../RunStorage.h"
#include <cassert>
#include <cstdio>

static void sample(Oven& oven, uint32_t now, float temperature)
{
    oven.sample(temperature, now);
    oven.tick(now);
}

int main()
{
    // Manual: la espera empieza al iniciar y deja de informarse al cruzar el objetivo.
    Oven manual;
    manual.begin(0);
    sample(manual, 0, 40);
    assert(manual.start(1000));
    assert(manual.phase == Phase::Preheat && manual.preheatElapsed(1000) == 0);
    sample(manual, 31000, 55);
    assert(manual.phase == Phase::Preheat && manual.preheatElapsed(31000) == 30000);
    manual.dirty = false;
    assert(manual.setTemp(65, 33000));  // Cambiar el objetivo no reinicia la espera.
    assert(manual.phase == Phase::Preheat && manual.preheatElapsed(33000) == 32000);
    sample(manual, 34000, 65);
    assert(manual.phase == Phase::Running && manual.preheatElapsed(40000) == 0);
    puts("PASS preheat elapsed time starts at Start and stops when the cycle begins counting");

    // PARAR en espera y retomar: la espera arranca de nuevo al retomar, no corre parada.
    Oven stopped;
    stopped.begin(0);
    sample(stopped, 0, 40);
    assert(stopped.start(1000));
    sample(stopped, 21000, 45);
    assert(stopped.preheatElapsed(21000) == 20000);
    assert(stopped.stop(22000));
    assert(stopped.phase == Phase::Idle && stopped.preheatElapsed(50000) == 0);
    sample(stopped, 59000, 45);
    assert(stopped.resumeStoppedCycle(60000));
    assert(stopped.phase == Phase::Preheat);
    assert(stopped.preheatElapsed(60000) == 0);
    sample(stopped, 75000, 45);
    assert(stopped.preheatElapsed(75000) == 15000);
    puts("PASS preheat elapsed time is zero while stopped and restarts on resume");

    // Programa: cada paso en espera reinicia la cuenta; en bajada no hay calor pero espera igual.
    ProgramLibrary lib;
    lib.revision = 2;
    lib.slots[0] = {80, 1};
    lib.slots[1] = {50, 1};
    lib.programs[0].count = 2;
    lib.programs[0].slots[1] = 1;
    Oven prog;
    prog.begin(0);
    sample(prog, 0, 25);
    assert(prog.selectProgram(lib, 0, 0) && prog.start(1000));
    sample(prog, 41000, 55);
    assert(prog.phase == Phase::Preheat && prog.preheatElapsed(41000) == 40000);
    sample(prog, 42000, 80);
    assert(prog.phase == Phase::Running && prog.preheatElapsed(42000) == 0);
    prog.dirty = false;
    prog.elapsedMs = prog.duration() - 1000;
    prog.lastTick = 42000;
    sample(prog, 43000, 80);  // Termina el paso 1: espera la bajada del paso 2.
    assert(prog.phase == Phase::Preheat && prog.program.index == 1 && prog.stepPending);
    prog.dirty = prog.stepPending = false;
    assert(prog.preheatElapsed(43000) == 0);
    sample(prog, 48000, 80);
    assert(prog.phase == Phase::Preheat && !prog.relay);
    assert(prog.preheatElapsed(48000) == 5000);
    sample(prog, 49000, 50);
    assert(prog.phase == Phase::Running && prog.preheatElapsed(49000) == 0);
    puts("PASS combined programs reset the preheat wait at each step, ascending and descending");

    // Reinicio con Preheat guardado: no suma apagado ni arranque; reancla en la primera lectura.
    Oven saved;
    saved.begin(0);
    sample(saved, 0, 40);
    assert(saved.start(1000));
    sample(saved, 51000, 50);
    assert(saved.preheatElapsed(51000) == 50000);
    const RunRecord record = runRecord(saved, 0);
    assert(validRunRecord(record) && record.cycle.phase == (uint32_t)Phase::Preheat);
    Oven reboot;
    reboot.begin(0);
    restoreRun(reboot, record, 5000);
    assert(reboot.phase == Phase::Preheat);
    assert(reboot.preheatElapsed(90000) == 0);  // Hasta la primera lectura fresca.
    sample(reboot, 90000, 50);
    assert(reboot.phase == Phase::Preheat && reboot.preheatElapsed(90000) == 0);
    sample(reboot, 95000, 50);
    assert(reboot.preheatElapsed(95000) == 5000);
    puts("PASS restored preheat reanchors on the first fresh reading without boot or outage");

    // Desborde de millis y falla de sensor: la espera no corre durante SensorFault.
    Oven wrap;
    wrap.begin(0);
    const uint32_t near = 0xFFFFFF00u;
    sample(wrap, near - 1000u, 40);
    assert(wrap.start(near));
    sample(wrap, near + 600u, 45);
    assert(wrap.preheatElapsed(near + 600u) == 600);
    Oven faulted;
    faulted.begin(0);
    sample(faulted, 0, 40);
    assert(faulted.start(1000));
    sample(faulted, 11000, 45);
    sample(faulted, 12000, NAN);
    assert(faulted.phase == Phase::SensorFault && faulted.preheatElapsed(20000) == 0);
    sample(faulted, 13000, 45);
    sample(faulted, 14000, 45);
    sample(faulted, 15000, 45);
    assert(faulted.resumeSensorCycle(15000));
    assert(faulted.phase == Phase::Preheat && faulted.preheatElapsed(15000) == 0);
    sample(faulted, 20000, 45);
    assert(faulted.preheatElapsed(20000) == 5000);
    puts("PASS preheat elapsed survives rollover, pauses in SensorFault and restarts on resume");

    // El registro persistido sigue usando la fase y el contador de siempre.
    Oven fresh;
    fresh.begin(0);
    sample(fresh, 0, 40);
    assert(fresh.start(1000));
    sample(fresh, 20000, 45);
    assert(fresh.elapsedMs == 0 && fresh.record(0).phase == (uint32_t)Phase::Preheat);
    puts("PASS preheat wait does not alter the stored cycle counter or phase");
    return 0;
}
