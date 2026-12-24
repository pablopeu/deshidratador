#include "../Outputs.h"
#include "../RunStorage.h"
#include "../OtaGate.h"
#include <cassert>
#include <cstdio>
#include <vector>

static void sample(Oven& oven, uint32_t now, float temperature)
{
    oven.sample(temperature, now);
    oven.tick(now);
}

static Oven running(uint32_t now = 0)
{
    Oven oven;
    oven.begin(now);
    sample(oven, now, 60);
    assert(oven.start(now));
    oven.dirty = false;
    return oven;
}

static void finish(Oven& oven, uint32_t now)
{
    oven.elapsedMs = oven.duration() - 1000;
    oven.lastTick = now - 1000;
    sample(oven, now, 60);
    assert(oven.phase == Phase::Done && oven.ventilation.cooling());
    oven.dirty = false;
}

int main()
{
    static_assert(cfg::FAN_RELAY == 23 && cfg::HEATER_SSR == 4, "Pinout acordado");
    // Misma politica y mismo orden de escritura que usa el INO.
    Outputs physical;
    std::vector<int> events;
    const auto heat = [&](bool on) { events.push_back(on ? 1 : -1); };
    const auto fan = [&](bool on) { events.push_back(on ? 2 : -2); };
    driveOutputs({true, true}, physical, heat, fan);
    assert((events == std::vector<int>{2, 1}));
    events.clear();
    driveOutputs({}, physical, heat, fan);
    assert((events == std::vector<int>{-1, -2}));
    events.clear();
    driveOutputs({true, false}, physical, heat, fan);
    assert(events.empty() && !physical.heater && !physical.fan);

    auto oven = running();
    auto out = requestedOutputs(oven, 0, true, true, false);
    assert(out.fan && !out.heater);  // El ventilador no espera el lockout de resistencia.
    sample(oven, 10000, 58);
    assert(oven.relay);
    out = requestedOutputs(oven, 10000, true, true, false);
    assert(out.fan && out.heater);
    for (int condition = 0; condition < 5; ++condition)
    {
        oven.dirty = condition == 3;
        oven.stepPending = condition == 4;
        out = requestedOutputs(oven, 10000, condition != 0, condition != 1, condition == 2);
        assert(!out.heater);
        if (condition < 3)
            assert(!out.fan);
    }
    oven.dirty = oven.stepPending = false;
    sample(oven, 11000, 62);
    out = requestedOutputs(oven, 11000, true, true, false);
    assert(!out.heater && out.fan);
    assert(!requestedOutputs(oven, 14001, true, true, false).heater);
    assert(oven.stop(11000));
    assert(!oven.ventilation.cooling());
    out = requestedOutputs(oven, 11000, true, true, false);
    assert(!out.heater && !out.fan);
    puts("PASS independent GPIO 23 fan / GPIO 4 SSR, ordered writes, lockout and durable safety gates");

    ProgramLibrary lib;
    lib.revision = 1;
    lib.slots[0] = {80, 1};
    lib.slots[1] = {50, 1};
    lib.programs[0].count = 2;
    lib.programs[0].slots[0] = 0;
    lib.programs[0].slots[1] = 1;
    Oven program;
    program.begin(0);
    sample(program, 0, 25);
    assert(program.selectProgram(lib, 0, 0) && program.start(0));
    sample(program, 1000, 80);
    program.elapsedMs = program.duration() - 1000;
    sample(program, 2000, 80);
    assert(program.stepPending && program.program.index == 1 && !program.ventilation.cooling());
    out = requestedOutputs(program, 2000, true, true, false);
    assert(out.fan && !out.heater);
    program.dirty = program.stepPending = false;  // Guardado/relectura simulado del paso.
    sample(program, 3000, 70);
    assert(program.phase == Phase::Preheat && program.elapsedMs == 0);
    out = requestedOutputs(program, 3000, true, true, false);
    assert(out.fan && !out.heater);
    sample(program, 4000, 50);
    finish(program, 5000);
    assert(program.program.index == 1 && program.ventilation.cooling());
    puts("PASS combined descent and durable step barrier keep fan ON; only final step opens cooldown");

    oven = running();
    finish(oven, 1000);
    const auto elapsed = oven.elapsedMs;
    auto restarted = oven;
    assert(restarted.start(1000) && !restarted.ventilation.cooling());
    assert(active(restarted.phase) && restarted.elapsedMs == 0);
    out = requestedOutputs(oven, 1000, true, true, false);
    assert(out.fan && !out.heater);
    sample(oven, 2000, 35);
    for (uint32_t now = 3000; now <= 31000; now += 1000)
    {
        sample(oven, now, 35);
        assert(oven.ventilation.cooling() && oven.elapsedMs == elapsed);
    }
    sample(oven, 32000, 35);
    assert(!oven.ventilation.cooling() && oven.ventilation.end == Ventilation::End::Temperature);
    assert(oven.phase == Phase::Done && !oven.relay);
    out = requestedOutputs(oven, 32000, true, true, false);
    assert(!out.fan && !out.heater);
    assert(oven.start(32000));
    puts("PASS completion keeps Done/counter, cools at <=35 C for 30 seconds, then both OFF and explicit new start");

    // Una excursion, lectura invalida o hueco temporal reinicia los 30 s; nunca el maximo.
    for (int disturbance = 0; disturbance < 3; ++disturbance)
    {
        oven = running();
        finish(oven, 1000);
        for (uint32_t now = 2000; now <= 21000; now += 1000)
            sample(oven, now, 34);
        if (disturbance == 0)
            sample(oven, 22000, 36);
        else if (disturbance == 1)
            sample(oven, 22000, NAN);
        else
            oven.tick(25001);
        for (uint32_t now = 26000; now < 56000; now += 1000)
        {
            sample(oven, now, 34);
            assert(oven.ventilation.cooling() && !oven.relay);
        }
        sample(oven, 56000, 34);
        assert(!oven.ventilation.cooling());
        if (disturbance)
            assert(oven.phase == Phase::SensorFault && !active(oven.suspendedPhase));
    }
    oven = running();
    finish(oven, 1000);
    sample(oven, 2000, NAN);
    oven.tick(1000 + cfg::COOLDOWN_MAX_MS - 1);
    assert(oven.ventilation.cooling());
    assert(requestedOutputs(oven, 1000 + cfg::COOLDOWN_MAX_MS - 1, true, true, false).fan);
    oven.tick(1000 + cfg::COOLDOWN_MAX_MS);
    assert(!oven.ventilation.cooling() && oven.ventilation.end == Ventilation::End::Timeout);
    assert(oven.phase == Phase::SensorFault && !oven.relay);
    puts("PASS cooldown sensor failure never heats/resumes, stability resets and strict 20-minute deadline survives invalid/stale input");

    for (auto phase : {Phase::Overheat, Phase::StorageFault, Phase::SystemFault})
    {
        oven = running();
        finish(oven, 1000);
        oven.fail(phase, 2000);
        out = requestedOutputs(oven, 2000, true, true, false);
        assert(!oven.ventilation.cooling() && !out.heater && !out.fan);
    }
    oven = running();
    finish(oven, 1000);
    assert(oven.stop(2000));
    assert(oven.phase == Phase::Idle && !oven.ventilation.cooling());
    out = requestedOutputs(oven, 2000, true, true, false);
    assert(!out.heater && !out.fan);
    puts("PASS explicit Stop and overheat/storage/system protection cancel cooldown and turn both outputs OFF");

    // Sin cambio del contenedor: Done restaurado abre una ventana nueva acotada, no calor.
    oven = running();
    finish(oven, 1000);
    const auto saved = runRecord(oven, 0);
    Oven restored;
    restoreRun(restored, saved, 100000);
    assert(restored.phase == Phase::Done && restored.ventilation.cooling());
    assert(restored.elapsedMs == elapsed && !restored.relay);
    sample(restored, 100001, 60);
    out = requestedOutputs(restored, 100001, true, true, false);
    assert(out.fan && !out.heater);
    OtaGate gate;
    assert(!mayReleaseControl(restored, out));
    if (mayReleaseControl(restored, out))
        gate.giveControl();
    assert(!gate.takeOta());
    // Un nuevo ciclo durante cooldown reutiliza Control; no hay hueco para OTA.
    auto next = restored;
    assert(next.start(100001));
    auto nextOutputs = requestedOutputs(next, 100001, true, true, false);
    assert(!mayReleaseControl(next, nextOutputs) && !gate.takeOta());
    restored.tick(100000 + cfg::COOLDOWN_MAX_MS);
    out = requestedOutputs(restored, 100000 + cfg::COOLDOWN_MAX_MS, true, true, false);
    assert(!out.fan && !out.heater);
    assert(mayReleaseControl(restored, out));
    if (mayReleaseControl(restored, out))
        gate.giveControl();
    assert(gate.takeOta());
    assert(!gate.takeControl());
    assert(!requestedOutputs(restored, 100000 + cfg::COOLDOWN_MAX_MS, true, true, true).fan);
    puts("PASS unchanged run-v2 restore, bounded Done ventilation and OTA exclusion until both outputs OFF");

    const uint32_t origin = UINT32_MAX - 15000;
    oven = running(origin - 1000);
    finish(oven, origin);
    for (uint32_t dt = 0; dt < 30000; dt += 1000)
    {
        sample(oven, origin + dt, 34);
        assert(oven.ventilation.cooling());
    }
    sample(oven, origin + 30000, 34);
    assert(!oven.ventilation.cooling());
    Ventilation gap;
    gap.start(0);
    gap.tick(0, 34, true);
    gap.tick(30000, 34, true);
    assert(gap.cooling());
    puts("PASS cooldown unsigned millis rollover and no false stable interval after an unobserved gap");

    // Modelo termico artificial, no calibrado: dos ambientes para salida por temperatura/limite.
    for (const float ambient : {25.0f, 40.0f})
    {
        oven = running();
        finish(oven, 1000);
        float temperature = 60;
        uint32_t seconds = 0;
        while (oven.ventilation.cooling() && seconds <= 1200)
        {
            ++seconds;
            out = requestedOutputs(oven, seconds * 1000, true, true, false);
            assert(out.fan && !out.heater);
            temperature += (ambient - temperature) / 180.0f;
            sample(oven, 1000 + seconds * 1000, temperature);
        }
        assert(oven.elapsedMs == elapsed && !oven.relay);
        assert(oven.ventilation.end == (ambient == 25 ? Ventilation::End::Temperature
                                                   : Ventilation::End::Timeout));
        printf("PASS artificial cooldown model ambient=%.0f C, fan OFF at %u s, T=%.2f C (not hardware)\n",
               ambient, seconds, temperature);
    }
}
