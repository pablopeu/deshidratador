#pragma once
#include "Config.h"
#include "ProgramTypes.h"
#include "Ventilation.h"
#include "Autotune.h"
#include "SensorDiagnostics.h"
#include <stdint.h>  // C/C++ standard library (no Arduino library to install)
#include <math.h>  // C/C++ standard library (no Arduino library to install)
#include <stddef.h>  // C/C++ standard library (no Arduino library to install)

// Pure control logic, no Arduino dependencies. Single owner: Arduino loop.
// Los estados forman parte del registro persistido. No cambiar su orden sin migrar NVS.
enum class Phase : uint32_t
{
    Idle,
    Preheat,
    Running,
    Done,
    SensorFault,
    Overheat,
    StorageFault,
    SystemFault
};
// Precalentamiento y marcha son los unicos estados con permiso logico de calor.
inline bool active(Phase p)
{
    return p == Phase::Preheat || p == Phase::Running;
}

// Todos los estados desde SensorFault en adelante son fallas bloqueantes.
inline bool fault(Phase p)
{
    return (uint32_t)p >= (uint32_t)Phase::SensorFault;
}

inline const char* phaseName(Phase p)
{
    switch (p)
    {
        case Phase::Idle:
            return "PARADO";
        case Phase::Preheat:
            return "CALENTANDO";
        case Phase::Running:
            return "EN MARCHA";
        case Phase::Done:
            return "FINALIZADO";
        case Phase::SensorFault:
            return "ERROR SENSOR";
        case Phase::Overheat:
            return "SOBRETEMPERATURA";
        case Phase::StorageFault:
            return "ERROR MEMORIA";
        default:
            return "ERROR SISTEMA";
    }
}

// Episodios del ciclo en RAM, también tras una reanudación por sensor.
struct CycleFaults
{
    uint32_t sensor = 0, overheat = 0, storage = 0, system = 0;
    uint32_t sensorByIssue[static_cast<unsigned>(SensorIssue::Count)]{};

    void addSensor(SensorIssue issue)
    {
        ++sensor;
        ++sensorByIssue[static_cast<unsigned>(issue)];
    }
};

// Formato binario NVS v1. Conservar orden, tamanos y magic al modificar el firmware.
struct Record
{
    uint32_t magic, temp, hours, phase, elapsedMs, rtcStamp, hash;
};
static_assert(sizeof(Record) == 7 * sizeof(uint32_t), "Conservar formato NVS v1");
// Checksum FNV-1a sobre los campos, excluyendo el propio hash. Detecta corrupcion accidental, no
// autentica datos.
inline uint32_t recordHash(const Record& r)
{
    const uint32_t a[] = {r.magic, r.temp, r.hours, r.phase, r.elapsedMs, r.rtcStamp};
    uint32_t h = 2166136261u;
    for (auto v : a)
        for (int i = 0; i < 4; i++)
        {
            h ^= (v >> (8 * i)) & 255u;
            h *= 16777619u;
        }
    return h;
}

inline bool validRecord(const Record& r, int minTemp = cfg::MIN_TEMP)
{
    return r.magic == 0x484F5201u && r.hash == recordHash(r) && r.temp >= (uint32_t)minTemp &&
           r.temp <= cfg::MAX_TEMP && r.hours >= cfg::MIN_HOURS && r.hours <= cfg::MAX_HOURS &&
           r.phase <= (uint32_t)Phase::SystemFault && r.elapsedMs <= 99u * 3600000u;
}

// Limpiar un enclavamiento termico guardado, sin cambiar setpoints ni tiempo.
// Usar solo tras reconocimiento local aceptado por Oven::acknowledge().
inline bool acknowledgeStoredThermalFault(Record& r)
{
    if (!validRecord(r) ||
        (r.phase != (uint32_t)Phase::SensorFault && r.phase != (uint32_t)Phase::Overheat))
        return false;
    r.phase = (uint32_t)Phase::Idle;
    r.hash = recordHash(r);
    return true;
}

// Nucleo sin dependencias Arduino; se puede probar en PC. now siempre proviene de millis().
class Oven
{
    void resumePhase(Phase previous, uint32_t now)
    {
        regulator.reset(now);
        lastTick = now;
        recovering = false;
        demand = actual < temp;
        output(false, now);
        change(previous, now);
        tick(now);  // dt=0: no contar el tiempo detenido.
    }

   public:
    // Setpoints actuales, fase, lectura y marcas temporales. relay es salida logica, no lectura
    // de contactos.
    int temp = cfg::DEFAULT_TEMP, hours = cfg::DEFAULT_HOURS;
    Phase phase = Phase::Idle;
    CycleFaults cycleFaults;
    SensorIssue sensorFaultIssue = SensorIssue::Unknown;
    float overheatAt = NAN;
    float actual = NAN;
    bool sensorOK = false, relay = false, demand = false, dirty = false;
    // relay conserva su nombre interno: ahora solicita solo la resistencia (SSR).
    Ventilation ventilation;
    ControlSettings control;
    SsrControl regulator;
    Autotune tune;
    uint32_t elapsedMs = 0, lastTick = 0, lastOff = 0, lastSample = 0;
    uint32_t preheatSince = 0;  // Inicio de la espera de temperatura; no cuenta si no es Preheat.
    bool sampled = false;
    bool recovering = false;
    ProgramRun program;
    bool stepPending = false;
    Phase suspendedPhase = Phase::Idle;
    Phase stoppedPhase = Phase::Idle;
    unsigned sensorStableReadings = 0;
    uint32_t sensorStableSince = 0, sensorStableLast = 0;
    void begin(uint32_t now)
    {
        lastTick = lastOff = now;
        regulator.reset(now);
    }

    uint32_t duration() const
    {
        return (uint32_t)hours * 3600000u;
    }

    // Restaurar solo tiempo acumulado; no sumar diferencia RTC. El rele sigue apagado hasta tener
    // sensor valido.
    void restore(const Record& r, uint32_t now)
    {
        tune = Autotune{};
        cycleFaults = {};
        sensorFaultIssue = SensorIssue::Unknown;
        overheatAt = NAN;
        output(false, now);
        program = ProgramRun{};
        program.manualTemp = r.temp;
        program.manualHours = r.hours;
        stepPending = false;
        temp = r.temp;
        hours = r.hours;
        phase = (Phase)r.phase;
        preheatSince = now;  // Se reancla en el primer tick con lectura fresca tras restaurar.
        ventilation.cancel();
        if (phase == Phase::Done)
            ventilation.start(now);
        suspendedPhase = Phase::Idle;
        stoppedPhase = Phase::Idle;
        sensorStableReadings = 0;
        elapsedMs = r.elapsedMs;
        recovering = active(phase);
        begin(now);
        demand = phase == Phase::Preheat;
        if (phase == Phase::Running && elapsedMs >= duration())
            change(Phase::Done, now);
    }

    Record record(uint32_t stamp) const
    {
        Record r{
            0x484F5201u, (uint32_t)temp, (uint32_t)hours, (uint32_t)phase, elapsedMs, stamp, 0};
        r.hash = recordHash(r);
        return r;
    }

    // Registrar instante del apagado para el intervalo minimo antes de reactivar.
    void output(bool on, uint32_t now)
    {
        if (relay && !on)
            lastOff = now;
        relay = on;
    }

    // Marcar transiciones para persistencia y cancelar demanda cuando se sale de un ciclo activo.
    void change(Phase p, uint32_t now)
    {
        if (!active(p))
            regulator.reset(now);
        if (fault(p))
            tune.abort(p == Phase::SensorFault ? TuneState::Sensor : TuneState::Cancelled);
        if (p == Phase::Done && active(phase))
            ventilation.start(now);
        if (p == Phase::Overheat || p == Phase::StorageFault || p == Phase::SystemFault)
        {
            ventilation.cancel();
            stoppedPhase = Phase::Idle;
        }
        if (phase != p)
        {
            if (p == Phase::Overheat)
                overheatAt = actual;
            if (p == Phase::Preheat)
                preheatSince = now;
            if (active(phase) || (phase == Phase::SensorFault && active(suspendedPhase)))
            {
                switch (p)
                {
                    case Phase::SensorFault: cycleFaults.addSensor(sensorFaultIssue); break;
                    case Phase::Overheat: ++cycleFaults.overheat; break;
                    case Phase::StorageFault: ++cycleFaults.storage; break;
                    case Phase::SystemFault: ++cycleFaults.system; break;
                    default: break;
                }
            }
            phase = p;
            dirty = true;
        }
        if (p != Phase::SensorFault)
            suspendedPhase = Phase::Idle;
        if (!active(p))
        {
            demand = false;
            output(false, now);
        }
    }

    // Enclavar falla; las fallas de memoria/sistema tienen prioridad sobre las termicas.
    void fail(Phase p, uint32_t now, SensorIssue issue = SensorIssue::Unknown)
    {
        if (!fault(phase) || p == Phase::StorageFault || p == Phase::SystemFault ||
            (p == Phase::Overheat && phase == Phase::SensorFault))
        {
            if (p == Phase::SensorFault && phase != p)
            {
                sensorFaultIssue = issue;
                if (active(phase))
                    suspendedPhase = phase;
            }
            change(p, now);
        }
    }

    // Una lectura antigua no habilita calor aunque el ultimo valor numerico sea plausible.
    bool fresh(uint32_t now) const
    {
        return sensorOK && (uint32_t)(now - lastSample) <= cfg::SENSOR_TIMEOUT_MS;
    }

    // Validar lectura DS18B20 (incluye rechazo de -127 C) y corte absoluto de sobretemperatura.
    void sample(float t, uint32_t now, SensorIssue issue = SensorIssue::None)
    {
        const bool continuous = sampled && fresh(now);
        lastSample = now;
        sampled = true;
        sensorOK = validSensorTemperature(t);
        actual = sensorOK ? t : NAN;
        if (!continuous || !sensorOK || t >= cfg::HIGH_LIMIT - 2)
            sensorStableReadings = 0;
        if (sensorOK && t < cfg::HIGH_LIMIT - 2)
        {
            if (!sensorStableReadings)
            {
                sensorStableReadings = 1;
                sensorStableSince = sensorStableLast = now;
            }
            else if (now - sensorStableLast >= cfg::SENSOR_CONVERSION_MS)
            {
                if (sensorStableReadings < cfg::SENSOR_RECOVERY_READINGS)
                    ++sensorStableReadings;
                sensorStableLast = now;
            }
        }
        if (!sensorOK)
        {
            fail(Phase::SensorFault, now, issue != SensorIssue::None ? issue :
                 isfinite(t) ? SensorIssue::OutOfRange : SensorIssue::Unknown);
        }
        else if (t >= cfg::HIGH_LIMIT)
        {
            fail(Phase::Overheat, now);
        }
    }

    // Evaluar protecciones, contador y control termico. La resta unsigned soporta rollover de
    // millis().
    void tick(uint32_t now)
    {
        const bool tuning = tune.running();
        tickControl(now);
        if (tuning && tune.running() && !fault(phase))
            output(tune.update(now, lastSample, actual, fresh(now)), now);
        if (tuning && !tune.running() && !fault(phase))
        {
            output(false, now);
            ventilation.start(now);
        }
        ventilation.tick(now, actual, fresh(now));
    }

    void tickControl(uint32_t now)
    {
        if (!control.valid())
        {
            fail(Phase::StorageFault, now);
            return;
        }
        uint32_t dt = now - lastTick;
        lastTick = now;
        if (sampled && !fresh(now))
        {
            sensorOK = false;
            actual = NAN;
            sensorStableReadings = 0;
            fail(Phase::SensorFault, now, SensorIssue::Expired);
        }
        if (!fresh(now))
        {
            output(false, now);
            return;
        }
        if (actual >= cfg::HIGH_LIMIT)
        {
            fail(Phase::Overheat, now);
            return;
        }
        // El primer tick con sensor valido tras restaurar establece el origen:
        // no sumar el tiempo de arranque anterior a esa lectura.
        if (recovering)
        {
            recovering = false;
            dt = 0;
            if (program.combined() && phase == Phase::Preheat)
                waitDirection();
            if (phase == Phase::Preheat)
                preheatSince = now;  // No sumar apagado ni arranque a la espera.
        }
        if (stepPending)
        {
            output(false, now);
            return;
        }
        // Acumular solo en marcha y saturar al tiempo objetivo, incluso si se redujeron las
        // horas.
        if (phase == Phase::Running)
        {
            uint32_t left = elapsedMs < duration() ? duration() - elapsedMs : 0;
            elapsedMs += dt < left ? dt : left;
            if (elapsedMs >= duration())
            {
                if (program.combined() && program.index + 1 < program.count)
                {
                    // El indice, ajustes y contador se guardan juntos antes de otro ON.
                    output(false, now);
                    ++program.index;
                    temp = program.steps[program.index].temp;
                    hours = program.steps[program.index].hours;
                    elapsedMs = 0;
                    waitDirection();
                    regulator.reset(now);
                    change(Phase::Preheat, now);
                    dirty = stepPending = true;
                    return;
                }
                change(Phase::Done, now);
                return;
            }
        }
        // Primer cruce del setpoint: pasa a marcha. El tiempo comienza en la siguiente iteracion.
        if (phase == Phase::Preheat &&
            (program.combined() && program.wait == 2 ? actual <= temp : actual >= temp))
        {
            change(Phase::Running, now);
        }
        if (!active(phase))
        {
            output(false, now);
            return;
        }
        if (phase == Phase::Preheat && program.combined() && program.wait == 2)
        {
            regulator.reset(now);
            demand = false;
            output(false, now);
            return;
        }
        if (control.enabled())
        {
            output(regulator.update(now, lastSample, actual, temp, control), now);
            return;
        }
        // Histeresis: apagar en limite superior y encender en inferior; en precalentamiento pedir
        // calor hasta alcanzar objetivo.
        if (actual >= temp + cfg::HYST)
            demand = false;
        else if (actual <= temp - cfg::HYST || (phase == Phase::Preheat && actual < temp))
            demand = true;
        // El tiempo minimo limita el encendido, nunca el apagado.
        if (!demand)
            output(false, now);
        else if (relay || (uint32_t)(now - lastOff) >= cfg::MIN_OFF_MS)
            output(true, now);
    }

    bool start(uint32_t now)
    {
        if (active(phase) || fault(phase) || tune.running() || !fresh(now) || actual >= cfg::HIGH_LIMIT)
            return false;
        ventilation.cancel();
        stoppedPhase = Phase::Idle;
        cycleFaults = {};
        regulator.reset(now);
        elapsedMs = 0;
        if (program.combined())
        {
            program.index = 0;
            temp = program.steps[0].temp;
            hours = program.steps[0].hours;
            waitDirection();
        }
        ++program.serial;
        lastTick = now;
        demand = actual < temp;
        change(Phase::Preheat, now);
        dirty = true;
        tick(now);
        return true;
    }

    void waitDirection()
    {
        program.wait = actual > temp ? 2 : 1;
        demand = program.wait == 1 && actual < temp;
    }

    bool selectionCurrent(const ProgramLibrary& lib) const
    {
        return !program.combined() ||
               (program.selected < (int)PROGRAM_COUNT && validLibrary(lib) &&
                program.revision == lib.revision && lib.programs[program.selected].count != 0);
    }

    bool selectProgram(const ProgramLibrary& lib, int id, uint32_t now)
    {
        if (active(phase) || fault(phase) || tune.running() || id < 0 || id >= (int)PROGRAM_COUNT ||
            !validLibrary(lib) || !lib.programs[id].count)
            return false;
        const auto serial = program.serial;
        const auto mt = program.manualTemp, mh = program.manualHours;
        program = ProgramRun{};
        program.manualTemp = mt;
        program.manualHours = mh;
        program.serial = serial;
        program.selected = id;
        program.count = lib.programs[id].count;
        program.revision = lib.revision;
        for (unsigned i = 0; i < program.count; ++i)
        {
            const auto slot = lib.programs[id].slots[i];
            program.steps[i] = {slot, lib.slots[slot].temp, lib.slots[slot].hours};
        }
        temp = program.steps[0].temp;
        hours = program.steps[0].hours;
        elapsedMs = 0;
        stoppedPhase = Phase::Idle;
        change(Phase::Idle, now);
        dirty = true;
        return true;
    }

    bool selectManual(uint32_t now)
    {
        if (active(phase) || fault(phase) || tune.running())
            return false;
        const auto mt = program.manualTemp, mh = program.manualHours, serial = program.serial;
        program = ProgramRun{};
        program.manualTemp = temp = mt;
        program.manualHours = hours = mh;
        program.serial = serial;
        elapsedMs = 0;
        stoppedPhase = Phase::Idle;
        change(Phase::Idle, now);
        dirty = true;
        return true;
    }

    bool stop(uint32_t now)
    {
        if (tune.running())
        {
            tune.abort();
            regulator.reset(now);
            output(false, now);
            dirty = true;
            return true;
        }
        if (ventilation.cooling())
        {
            ventilation.cancel();
            if (!fault(phase))
                change(Phase::Idle, now);
            dirty = true;
            return true;
        }
        if (phase == Phase::SensorFault && active(suspendedPhase))
        {
            // Cancelar el automático y conservar el avance para un /resumir explícito.
            stoppedPhase = suspendedPhase;
            suspendedPhase = Phase::Idle;
            dirty = true;
            return true;
        }
        if (!active(phase))
            return false;
        stoppedPhase = phase;
        change(Phase::Idle, now);
        return true;
    }

    // Solo se reconocen fallas termicas con sensor fresco y margen por debajo del limite; no
    // inicia un nuevo ciclo.
    bool acknowledge(uint32_t now)
    {
        if ((phase != Phase::SensorFault && phase != Phase::Overheat) || !fresh(now) ||
            actual >= cfg::HIGH_LIMIT - 2)
            return false;
        change(Phase::Idle, now);
        return true;
    }

    bool sensorObserving() const
    {
        return phase == Phase::SensorFault && active(suspendedPhase);
    }

    // El reconocimiento remoto solo permite SensorFault tras recuperacion estable.
    bool sensorRestartReady(uint32_t now) const
    {
        return phase == Phase::SensorFault && fresh(now) && actual < cfg::HIGH_LIMIT - 2 &&
               sensorStableReadings >= cfg::SENSOR_RECOVERY_READINGS &&
               now - sensorStableSince >= cfg::SENSOR_RECOVERY_MS;
    }

    // Retomar un ciclo interrumpido; no es un nuevo Start y no reinicia pasos ni contador.
    bool resumeSensorCycle(uint32_t now)
    {
        if (!sensorRestartReady(now) || !active(suspendedPhase))
            return false;
        resumePhase(suspendedPhase, now);
        return true;
    }

    // Tiempo en espera de temperatura (Preheat): el ciclo todavia no cuenta sus horas.
    // Tras restaurar no corre hasta la primera lectura fresca.
    uint32_t preheatElapsed(uint32_t now) const
    {
        return phase == Phase::Preheat && !recovering ? now - preheatSince : 0;
    }

    // Falla de sensor sin ciclo suspendido (parado, finalizado o cooldown): al confirmar
    // lecturas frescas y estables vuelve a Idle, sin iniciar ni tocar una parada guardada.
    bool recoverIdleSensor(uint32_t now)
    {
        if (phase != Phase::SensorFault || active(suspendedPhase) || !sensorRestartReady(now))
            return false;
        change(Phase::Idle, now);
        return true;
    }

    bool stoppedCycleReady(uint32_t now) const
    {
        if (tune.running() || ventilation.cooling() || !active(stoppedPhase) || !control.valid())
            return false;
        if (phase == Phase::SensorFault)
            return sensorRestartReady(now);
        return phase == Phase::Idle && fresh(now) && actual < cfg::HIGH_LIMIT;
    }

    bool resumeStoppedCycle(uint32_t now)
    {
        if (!stoppedCycleReady(now))
            return false;
        const Phase previous = stoppedPhase;
        stoppedPhase = Phase::Idle;
        resumePhase(previous, now);
        return true;
    }

    bool setTemp(int n, uint32_t now)
    {
        if (program.combined() || tune.running() || n < cfg::MIN_TEMP || n > cfg::MAX_TEMP)
            return false;
        if (temp != n)
        {
            temp = n;
            stoppedPhase = Phase::Idle;
            regulator.reset(now);
            program.manualTemp = n;
            dirty = true;
        }
        tick(now);
        return true;
    }

    // Reevaluar de inmediato: reducir horas por debajo de lo transcurrido finaliza el ciclo.
    bool setHours(int n, uint32_t now)
    {
        if (program.combined() || tune.running() || n < cfg::MIN_HOURS || n > cfg::MAX_HOURS)
            return false;
        if (hours != n)
        {
            hours = n;
            stoppedPhase = Phase::Idle;
            program.manualHours = n;
            dirty = true;
        }
        tick(now);
        return true;
    }

    bool startAutotune(uint32_t now, unsigned target)
    {
        if (active(phase) || fault(phase) || ventilation.cooling() || !fresh(now) ||
            actual >= cfg::HIGH_LIMIT - 2 || sensorStableReadings < cfg::SENSOR_RECOVERY_READINGS ||
            now - sensorStableSince < cfg::SENSOR_RECOVERY_MS ||
            !tune.start(now, actual, target))
            return false;
        regulator.reset(now);
        output(false, now);
        dirty = true;  // Verificar el registro parado antes de permitir excitacion.
        return true;
    }
};
