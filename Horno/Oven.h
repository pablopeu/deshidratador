#pragma once
#include "Config.h"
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

// Formato binario NVS v1. Conservar orden, tamanos y magic al modificar el firmware.
struct Record
{
    uint32_t magic, temp, hours, phase, elapsedMs, rtcStamp, hash;
};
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

inline bool validRecord(const Record& r, int minTemp = cfg::PROD_MIN_TEMP)
{
    return r.magic == 0x484F5201u && r.hash == recordHash(r) && r.temp >= (uint32_t)minTemp &&
           r.temp <= cfg::MAX_TEMP && r.hours >= cfg::MIN_HOURS && r.hours <= cfg::MAX_HOURS &&
           r.phase <= (uint32_t)Phase::SystemFault && r.elapsedMs <= 99u * 3600000u;
}

// Mantener el registro de produccion compatible con versiones anteriores.
// El banco tiene su propio registro persistente y acepta setpoints desde 20 C.
inline const char* cycleRecordKey(bool bench)
{
    return bench ? "record-debug" : "record";
}

// Primera instalacion de banco con persistencia: importar ajustes, pero nunca
// iniciar un ciclo de produccion antiguo. Conservar fallas enclavadas.
inline Record initialBenchRecord(Record r)
{
    if (active((Phase)r.phase))
    {
        r.phase = (uint32_t)Phase::Idle;
        r.elapsedMs = 0;
    }
    r.hash = recordHash(r);
    return r;
}

// Limpiar un enclavamiento termico guardado, sin cambiar setpoints ni tiempo.
// Usar solo tras reconocimiento local aceptado por Oven::acknowledge().
inline bool acknowledgeStoredThermalFault(Record& r)
{
    if (!validRecord(r) || (r.phase != (uint32_t)Phase::SensorFault &&
                            r.phase != (uint32_t)Phase::Overheat))
        return false;
    r.phase = (uint32_t)Phase::Idle;
    r.hash = recordHash(r);
    return true;
}

// Nucleo sin dependencias Arduino; se puede probar en PC. now siempre proviene de millis().
class Oven
{
   public:
    // Setpoints actuales, fase, lectura y marcas temporales. relay es salida logica, no lectura
    // de contactos.
    int temp = cfg::DEFAULT_TEMP, hours = cfg::DEFAULT_HOURS;
    Phase phase = Phase::Idle;
    float actual = NAN;
    bool sensorOK = false, relay = false, demand = false, dirty = false;
    uint32_t elapsedMs = 0, lastTick = 0, lastOff = 0, lastSample = 0;
    bool sampled = false;
    void begin(uint32_t now)
    {
        lastTick = lastOff = now;
    }

    uint32_t duration() const
    {
        return (uint32_t)hours * 3600000u;
    }

    // Restaurar solo tiempo acumulado; no sumar diferencia RTC. El rele sigue apagado hasta tener
    // sensor valido.
    void restore(const Record& r, uint32_t now)
    {
        temp = r.temp;
        hours = r.hours;
        phase = (Phase)r.phase;
        elapsedMs = r.elapsedMs;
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
        if (phase != p)
        {
            phase = p;
            dirty = true;
        }
        if (!active(p))
        {
            demand = false;
            output(false, now);
        }
    }

    // Enclavar falla; las fallas de memoria/sistema tienen prioridad sobre las termicas.
    void fail(Phase p, uint32_t now)
    {
        if (!fault(phase) || p == Phase::StorageFault || p == Phase::SystemFault)
            change(p, now);
    }

    // Una lectura antigua no habilita calor aunque el ultimo valor numerico sea plausible.
    bool fresh(uint32_t now) const
    {
        return sensorOK && (uint32_t)(now - lastSample) <= cfg::SENSOR_TIMEOUT_MS;
    }

    // Validar lectura DS18B20 (incluye rechazo de -127 C) y corte absoluto de sobretemperatura.
    void sample(float t, uint32_t now)
    {
        lastSample = now;
        sampled = true;
        sensorOK = isfinite(t) && t >= -30.0f && t <= 125.0f;
        actual = sensorOK ? t : NAN;
        if (!sensorOK)
        {
            fail(Phase::SensorFault, now);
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
        uint32_t dt = now - lastTick;
        lastTick = now;
        if (sampled && !fresh(now))
        {
            sensorOK = false;
            actual = NAN;
            fail(Phase::SensorFault, now);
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
        // Acumular solo en marcha y saturar al tiempo objetivo, incluso si se redujeron las
        // horas.
        if (phase == Phase::Running)
        {
            uint32_t left = elapsedMs < duration() ? duration() - elapsedMs : 0;
            elapsedMs += dt < left ? dt : left;
            if (elapsedMs >= duration())
            {
                change(Phase::Done, now);
                return;
            }
        }
        // Primer cruce del setpoint: pasa a marcha. El tiempo comienza en la siguiente iteracion.
        if (phase == Phase::Preheat && actual >= temp)
        {
            change(Phase::Running, now);
        }
        if (!active(phase))
        {
            output(false, now);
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
        if (active(phase) || fault(phase) || !fresh(now) || actual >= cfg::HIGH_LIMIT)
            return false;
        elapsedMs = 0;
        lastTick = now;
        demand = actual < temp;
        change(Phase::Preheat, now);
        dirty = true;
        tick(now);
        return true;
    }

    bool stop(uint32_t now)
    {
        if (!active(phase))
            return false;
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

    bool setTemp(int n, uint32_t now)
    {
        if (n < cfg::MIN_TEMP || n > cfg::MAX_TEMP)
            return false;
        if (temp != n)
        {
            temp = n;
            dirty = true;
        }
        tick(now);
        return true;
    }

    // Reevaluar de inmediato: reducir horas por debajo de lo transcurrido finaliza el ciclo.
    bool setHours(int n, uint32_t now)
    {
        if (n < cfg::MIN_HOURS || n > cfg::MAX_HOURS)
            return false;
        if (hours != n)
        {
            hours = n;
            dirty = true;
        }
        tick(now);
        return true;
    }
};
