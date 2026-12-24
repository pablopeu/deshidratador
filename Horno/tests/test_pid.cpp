#include "../ControlStorage.h"
#include "../ControlActions.h"
#include "../Outputs.h"
#include "../OtaGate.h"
#include "../RunStorage.h"
#include "../OvenNetwork.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include <deque>

struct Memory
{
    std::map<std::string, std::vector<uint8_t>> data;
    int writes = 0, failAt = 0, failure = 0;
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
        if (data[key].size() != size) return 0;
        memcpy(out, data[key].data(), size);
        return size;
    }
    size_t putBytes(const char* key, const void* in, size_t size)
    {
        ++writes;
        if (writes == failAt && failure == 1) return 0;
        if (writes == failAt && failure == 2) return size; // Falso exito sin escribir.
        const auto* bytes = (const uint8_t*)in;
        data[key] = {bytes, bytes + (writes == failAt && failure == 3 ? size - 1 : size)};
        if (writes == failAt && failure == 4) data[key][0] ^= 1;
        return size;
    }
};

static const ControlSettings calibration{ControlMode::Pi, 32000, 60000, 60};

static void at(Oven& oven, uint32_t now, float value)
{
    oven.sample(value, now);
    oven.tick(now);
}

static Oven tuning(uint32_t origin = 0)
{
    Oven oven;
    oven.begin(origin);
    for (unsigned i = 0; i < 3; ++i) at(oven, origin + i * 1000, 25);
    assert(oven.startAutotune(origin + 2000, 60));
    oven.dirty = false; // Simular escritura/relectura verificada del registro inactivo.
    return oven;
}

struct Plant
{
    double temperature = 25, ambient = 25, gain = 80, tau = 240;
    std::deque<double> delay;
    explicit Plant(unsigned seconds = 20) : delay(seconds + 1, 0) {}
    void step(bool heat)
    {
        delay.push_back(heat ? 1 : 0);
        const double power = delay.front();
        delay.pop_front();
        temperature += (ambient + gain * power - temperature) / tau;
    }
    float reading() const
    {
        return roundf(temperature * 16) / 16;
    }
};

static ControlSettings syntheticTune(unsigned delay, double tau)
{
    Plant plant(delay);
    plant.tau = tau;
    Oven oven = tuning();
    for (uint32_t now = 3000; now <= cfg::TUNE_MAX_MS + 3000 && oven.tune.running(); now += 1000)
    {
        at(oven, now, plant.reading());
        const auto outputs = requestedOutputs(oven, now, true, true, false);
        assert(!outputs.heater || outputs.fan);
        assert(oven.phase == Phase::Idle && oven.elapsedMs == 0 && oven.program.serial == 0);
        plant.step(outputs.heater);
    }
    printf("SYNTHETIC autotune: delay=%u s tau=%.0f s state=%s Ku=%.3f Pu=%.1f s\n",
           delay, tau, tuneName(oven.tune.state), oven.tune.result.kuMilli / 1000.0,
           oven.tune.result.periodMs / 1000.0);
    assert(oven.tune.state == TuneState::Ready && oven.tune.result.calibrated());
    assert(oven.control.mode == ControlMode::Hysteresis); // Pendiente de Guardar.
    assert(oven.ventilation.cooling() && !oven.relay);
    return oven.tune.result;
}

struct Metrics { double peak = 0, error = 0; };
static Metrics compare(ControlSettings settings, unsigned delay, double tau)
{
    Plant plant(delay);
    plant.tau = tau;
    Oven oven;
    oven.control = settings;
    oven.begin(0);
    at(oven, 0, plant.reading());
    assert(oven.start(0));
    oven.dirty = false;
    Metrics metrics;
    for (uint32_t sec = 1; sec <= 3600; ++sec)
    {
        at(oven, sec * 1000, plant.reading());
        assert(!fault(oven.phase));
        oven.dirty = false;
        const auto outputs = requestedOutputs(oven, sec * 1000, true, true, false);
        assert(outputs.fan);
        plant.step(outputs.heater);
        if (plant.temperature - 60 > metrics.peak) metrics.peak = plant.temperature - 60;
        if (sec > 1800) metrics.error += fabs(plant.temperature - 60) / 1800;
    }
    assert(oven.phase == Phase::Running);
    return metrics;
}

int main()
{
    Memory memory;
    StoredControl loaded;
    assert(loadControl(memory, loaded) && !loaded.settings.calibrated() && memory.writes == 0);
    assert(writeControl(memory, calibration));
    assert(loadControl(memory, loaded) && sameControl(loaded.settings, calibration));
    const Memory committed = memory;
    auto next = calibration;
    next.mode = ControlMode::Pid;
    next.kuMilli = 41000;
    for (int step = 1; step <= 2; ++step)
        for (int failure = 1; failure <= 4; ++failure)
        {
            memory = committed;
            memory.failAt = memory.writes + step;
            memory.failure = failure;
            assert(!writeControl(memory, next));
            if (step == 1 || failure == 1 || failure == 2)
                assert(loadControl(memory, loaded) && sameControl(loaded.settings, calibration));
            else
                assert(!loadControl(memory, loaded)); // Marcador activo corrupto bloquea.
        }
    for (const auto* key : {CONTROL_HEAD, CONTROL_BANKS[0]})
        for (unsigned byte = 0; byte < committed.data.at(key).size(); ++byte)
        {
            memory = committed;
            memory.data[key][byte] ^= 1;
            assert(!loadControl(memory, loaded));
        }
    memory = committed;
    assert(writeControl(memory, next) && loadControl(memory, loaded));
    assert(sameControl(next, loaded.settings) && loaded.generation == 2 && loaded.bank == 1);
    memory.data[CONTROL_BANKS[0]][0] ^= 1; // Banco inactivo no es fallback.
    assert(loadControl(memory, loaded) && sameControl(next, loaded.settings));
    memory = Memory{};
    memory.data[CONTROL_BANKS[0]] = {1, 2, 3}; // Primer commit interrumpido.
    assert(loadControl(memory, loaded) && !loaded.settings.calibrated());
    memory.data[CONTROL_HEAD] = {};
    assert(!loadControl(memory, loaded));
    puts("PASS control banks: absent/commit, failed/partial/false-success/corrupt writes, every-byte corruption, interrupted staging and no active fallback");

    for (int failure = 0; failure <= 4; ++failure)
    {
        Memory store = committed;
        Oven saved;
        saved.control = calibration;
        saved.elapsedMs = 123456;
        saved.tune.state = TuneState::Ready;
        saved.tune.result = next;
        OtaGate gate;
        gate.giveControl();
        auto reserve = [&]() { return gate.takeControl(); };
        auto save = [&](const ControlSettings& value)
        {
            assert(!gate.takeOta() && sameControl(saved.control, calibration));
            assert(!requestedOutputs(saved, 0, true, true, false).heater);
            return writeControl(store, value);
        };
        assert(saveController(saved, 0, 2, false, reserve, save) == ControlResult::Interlocked);
        assert(gate.takeOta());
        assert(saveController(saved, 0, 2, true, reserve, save) == ControlResult::Interlocked);
        gate.giveOta();
        store.failAt = store.writes + 1;
        store.failure = failure;
        const auto result = saveController(saved, 0, 2, true, reserve, save);
        assert(saved.elapsedMs == 123456 && saved.program.serial == 0);
        if (failure)
        {
            assert(result == ControlResult::StorageFailed && saved.phase == Phase::StorageFault);
            assert(sameControl(saved.control, calibration) && !saved.relay);
        }
        else
        {
            assert(result == ControlResult::Saved && sameControl(saved.control, next));
            assert(saved.phase == Phase::Idle && saved.tune.state == TuneState::Saved);
        }
    }
    puts("PASS shared save action reserves OTA, verifies NVS before RAM activation, rejects unhealthy/interlocked saves and never starts/reset counters");

    {
        Oven start;
        start.begin(0);
        for (unsigned i = 0; i < 3; ++i) at(start, i * 1000, 25);
        OtaGate gate;
        gate.giveControl();
        const auto reserve = [&]() { return gate.takeControl(); };
        assert(gate.takeOta());
        assert(startControlTune(start, 2000, 60, true, reserve) == ControlResult::Interlocked);
        assert(!start.tune.running());
        gate.giveOta();
        assert(startControlTune(start, 2000, 60, false, reserve) == ControlResult::Interlocked);
        assert(startControlTune(start, 2000, 60, true, reserve) == ControlResult::Started);
        assert(!gate.takeOta() && start.dirty && start.phase == Phase::Idle);
        for (uint32_t ms = 3000; ms <= 12000; ms += 1000) at(start, ms, 25);
        assert(start.relay && !requestedOutputs(start, 12000, true, true, false).heater);
        Memory store;
        assert(writeRun(store, runRecord(start, 0)));
        start.dirty = false;
        assert(requestedOutputs(start, 12000, true, true, false).heater);
        assert(start.stop(12000));
        assert(mayReleaseControl(start, requestedOutputs(start, 12000, true, true, false)));
        gate.giveControl();
        assert(gate.takeOta());
    }
    puts("PASS shared autotune start: concurrent OTA/health reject, durable run barrier precedes heat, Stop releases only after both outputs OFF");

    SsrControl pid;
    pid.reset(0);
    assert(!pid.update(9999, 9999, 55, 60, calibration));
    assert(pid.update(10000, 10000, 55, 60, calibration));
    assert(fabsf(pid.percent() - 50) < 0.01f);
    assert(pid.update(10999, 10000, 55, 60, calibration));
    assert(!pid.update(11000, 10000, 55, 60, calibration));
    assert(pid.update(12000, 12000, 55, 60, calibration));
    assert(!pid.update(12001, 12001, 62, 60, calibration)); // Duplicado <800 ms no sustituye conversion.
    // El corte sobre objetivo lo prueba Oven con conversion fresca separada.
    assert(!pid.update(16001, 12000, 55, 60, calibration));
    pid.reset(0);
    for (uint32_t now = 10000; now <= 300000; now += 1000)
        assert(pid.update(now, now, 20, 80, calibration));
    assert(!pid.update(301000, 301000, 80, 80, calibration) && pid.percent() == 0);
    const uint32_t origin = UINT32_MAX - 5000;
    pid.reset(origin);
    assert(pid.update(origin + 10000, origin + 10000, 55, 60, calibration));
    assert(!pid.update(origin + 11000, origin + 10000, 55, 60, calibration));
    puts("PASS SSR 2-second duty, startup inhibition, no stale power, anti-windup and unsigned millis rollover");

    Oven oven;
    oven.control = calibration;
    oven.begin(0);
    at(oven, 0, 25);
    assert(oven.start(0));
    oven.dirty = false;
    for (uint32_t now = 1000; now <= 10000; now += 1000) at(oven, now, 25);
    assert(oven.relay);
    at(oven, 11000, 60);
    assert(oven.phase == Phase::Running && oven.elapsedMs == 0);
    at(oven, 12000, 59);
    assert(oven.elapsedMs == 1000);
    const uint32_t elapsed = oven.elapsedMs;
    at(oven, 13000, NAN);
    assert(oven.phase == Phase::SensorFault && !oven.relay);
    for (uint32_t now = 14000; now <= 16000; now += 1000) at(oven, now, 55);
    assert(oven.resumeSensorCycle(16000) && oven.elapsedMs == elapsed && !oven.relay);
    for (uint32_t now = 17000; now < 26000; now += 1000)
    {
        at(oven, now, 55);
        assert(!oven.relay);
    }
    at(oven, 26000, 55);
    assert(oven.relay);
    assert(oven.setTemp(50, 26000) && !oven.relay);
    auto invalid = calibration;
    invalid.periodMs = 0;
    oven.control = invalid;
    oven.tick(26000);
    assert(oven.phase == Phase::StorageFault && !oven.relay);
    puts("PASS PI preserves first-cross counter, protected sensor resume, setpoint reset and invalid settings fail closed");

    for (int reason = 0; reason < 4; ++reason)
    {
        oven = tuning();
        for (uint32_t now = 3000; now <= 12000; now += 1000) at(oven, now, 25);
        assert(oven.relay && oven.tune.running());
        OtaGate gate;
        const auto outputs = requestedOutputs(oven, 12000, true, true, false);
        assert(outputs.fan && outputs.heater && !mayReleaseControl(oven, outputs));
        assert(!gate.takeOta());
        assert(!requestedOutputs(oven, 12000, false, true, false).heater);
        assert(!requestedOutputs(oven, 12000, true, false, false).heater);
        assert(!requestedOutputs(oven, 12000, true, true, true).heater);
        assert(!oven.start(12000) && !oven.setHours(3, 12000) && !oven.setTemp(70, 12000));
        if (reason == 0) assert(oven.stop(12000));
        if (reason == 1) at(oven, 13000, NAN);
        if (reason == 2) at(oven, 13000, 85);
        if (reason == 3) oven.fail(Phase::StorageFault, 12000);
        assert(!oven.tune.running() && !oven.relay);
        assert(oven.elapsedMs == 0 && oven.program.serial == 0 && !oven.control.calibrated());
    }
    oven = tuning();
    Oven reboot;
    restoreRun(reboot, runRecord(oven, 0), 2000);
    assert(!reboot.tune.running() && !reboot.relay && reboot.phase == Phase::Idle);
    for (const auto action : {Action::StartAutotune, Action::SaveControl, Action::CancelAutotune})
        assert(!remoteActionAllowed(action));
    puts("PASS explicit local autotune, no drying counter/identity changes, cancellation, faults, reboot OFF, health/OTA gates and positive remote allowlist");

    oven = tuning();
    for (uint32_t now = 3000; now <= cfg::TUNE_RESPONSE_MS + 2000; now += 1000) at(oven, now, 25);
    assert(oven.tune.state == TuneState::NoResponse && !oven.relay);
    assert(oven.tune.temperatureRise() == 0);
    oven = tuning();
    at(oven, 3000, 68);
    assert(oven.tune.state == TuneState::Limit && !oven.relay);
    oven = tuning();
    at(oven, 13000, 25); // Sin observar conversiones durante 11 s: no permite calor viejo.
    at(oven, 17000, 26);
    assert(oven.tune.state == TuneState::Sensor && !oven.relay);
    puts("PASS autotune no response, target-relative/absolute limits and missing conversion rejection");

    oven = tuning();
    for (uint32_t now = 3000; now <= 10000; now += 1000) at(oven, now, 25);
    at(oven, 11000, 61);
    for (uint32_t now = 12000; now <= 912000; now += 1000) at(oven, now, 61);
    assert(oven.tune.state == TuneState::Timeout && !oven.relay);
    assert(oven.tune.timeout == TuneTimeout::Leg);
    oven = tuning(UINT32_MAX - 5000);
    for (uint32_t dt = 3000; dt <= cfg::TUNE_RESPONSE_MS + 2000; dt += 1000)
        at(oven, UINT32_MAX - 5000 + dt, 25);
    assert(oven.tune.state == TuneState::NoResponse && !oven.relay);
    puts("PASS autotune never-cooling plant timeout and no-response deadline across millis rollover");

    for (int slow = 0; slow < 2; ++slow)
    {
        Autotune trace;
        assert(trace.start(0, 25, 60));
        for (uint32_t ms = 1000; ms <= cfg::TUNE_MAX_MS && trace.running(); ms += 1000)
        {
            const double seconds = ms / 1000.0;
            const double amplitude = slow ? 2 : seconds < 250 ? 2 : 5;
            const double period = slow ? 1200 : 100;
            trace.update(ms, ms, 60 + amplitude * cos(2 * 3.141592654 * seconds / period), true);
        }
        assert(trace.state == (slow ? TuneState::Timeout : TuneState::Unstable));
        assert(trace.timeout == (slow ? TuneTimeout::Total : TuneTimeout::None));
        assert(!trace.result.calibrated());
        if (!slow)
        {
            assert(trace.stability.reason == TuneInstability::AmplitudeVariation);
            char diagnostic[100];
            describeTuneInstability(diagnostic, sizeof(diagnostic), trace.stability);
            assert(strstr(diagnostic, "Amplitud del ciclo") && strstr(diagnostic, "25%"));
        }
    }
    puts("PASS autotune rejects changing oscillation amplitude and enforces 45-minute total deadline with fresh readings");

    TuneStability timing{{2, 2, 2, 2}, 0, 0, {40000, 40000, 40000, 80000}};
    timing.evaluate();
    assert(timing.reason == TuneInstability::PeriodVariation && timing.outlier == 3);
    timing = {{0.69f, 0.69f, 0.69f, 0.69f}, 0, 0, {40000, 40000, 40000, 40000}};
    timing.evaluate();
    assert(timing.reason == TuneInstability::AmplitudeRange);
    timing = {{0.7f, 0.7f, 0.7f, 0.7f}, 0, 0, {40000, 40000, 40000, 40000}};
    timing.evaluate();
    assert(timing.reason == TuneInstability::None);
    timing = {{2, 2, 2, 2}, 0, 0, {19000, 19000, 19000, 19000}};
    timing.evaluate();
    assert(timing.reason == TuneInstability::PeriodRange);
    puts("PASS autotune diagnosis distinguishes period variation and mean range failures");

    for (const unsigned delay : {12u, 25u})
    {
        const auto tuned = syntheticTune(delay, 240);
        const auto hysteresis = compare({}, delay, 240);
        const auto pi = compare(tuned, delay, 240);
        auto pidSettings = tuned;
        pidSettings.mode = ControlMode::Pid;
        const auto fullPid = compare(pidSettings, delay, 240);
        printf("SYNTHETIC comparison delay=%u s: HYST peak=%.2f MAE=%.2f; PI peak=%.2f MAE=%.2f; PID peak=%.2f MAE=%.2f C\n",
               delay, hysteresis.peak, hysteresis.error, pi.peak, pi.error, fullPid.peak, fullPid.error);
        assert(pi.peak < hysteresis.peak && pi.error < hysteresis.error);
        assert(fullPid.peak < hysteresis.peak && fullPid.error < hysteresis.error);
    }
    puts("PASS synthetic autotune/PI/PID comparison on delayed thermal plants; results are not hardware tuning");

    // Receta 80->50->80, carga/inercia distinta y ruido cuantizado: misma calibracion sintetica.
    const auto reference = syntheticTune(20, 240);
    Plant plant(25);
    plant.gain = 75;
    plant.tau = 320;
    ProgramLibrary library;
    library.revision = 1;
    library.slots[0] = {80, 1};
    library.slots[1] = {50, 1};
    library.programs[0].count = 3;
    library.programs[0].slots[0] = 0;
    library.programs[0].slots[1] = 1;
    library.programs[0].slots[2] = 0;
    oven = Oven{};
    oven.control = reference;
    oven.begin(0);
    at(oven, 0, plant.reading());
    assert(oven.selectProgram(library, 0, 0) && oven.start(0));
    library.slots[0].temp = 70; // No altera la copia congelada de A a 80 C.
    ++library.revision;
    bool coolingStep = false;
    for (uint32_t sec = 1; sec <= 25000 && active(oven.phase); ++sec)
    {
        if (sec == 2000) plant.ambient = 28;
        const float noise = sec % 3 == 0 ? 0.125f : sec % 3 == 1 ? -0.125f : 0;
        at(oven, sec * 1000, plant.reading() + noise);
        assert(!fault(oven.phase));
        assert(oven.program.steps[0].temp == 80 && oven.program.steps[2].temp == 80);
        auto outputs = requestedOutputs(oven, sec * 1000, true, true, false);
        if (oven.stepPending)
        {
            assert(!outputs.heater && outputs.fan);
            oven.dirty = oven.stepPending = false; // Simular commit de paso completo.
        }
        oven.dirty = false;
        if (oven.program.index == 1 && oven.phase == Phase::Preheat)
        {
            coolingStep = true;
            assert(!outputs.heater && outputs.fan && oven.elapsedMs == 0);
        }
        plant.step(outputs.heater);
    }
    assert(coolingStep && oven.phase == Phase::Done && oven.program.index == 2);
    assert(oven.elapsedMs == 3600000 && oven.program.serial == 1 && oven.ventilation.cooling());
    assert(!oven.selectionCurrent(library));
    puts("PASS synthetic 80-50-80 recipe, changed load/ambient/noise, frozen repeated step, passive heater OFF with fan ON, durable barrier and final cooldown");
}
