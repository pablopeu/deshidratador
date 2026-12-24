#pragma once
#include "OvenNetwork.h"
#include <stdarg.h>  // Biblioteca estandar C++
#include <stdio.h>  // Biblioteca estandar C++
#include <string.h>  // Biblioteca estandar C++

// Texto acotado para el informe: cada agregado trunca sin desbordar y deja el cierre.
struct ReportText
{
    char text[900]{};
    size_t used = 0;
    void append(const char* format, ...) __attribute__((format(printf, 2, 3)));
};

inline void ReportText::append(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    if (used < sizeof(text) - 1)
    {
        const int written = vsnprintf(text + used, sizeof(text) - used, format, args);
        if (written > 0)
            used += (size_t)written >= sizeof(text) - used ? sizeof(text) - used - 1
                                                            : (size_t)written;
    }
    va_end(args);
    text[used] = 0;
}

// Nombre del estado en palabras simples para el usuario final.
inline const char* plainState(const Snapshot& s)
{
    if (fault(s.phase))
        return phaseName(s.phase);
    if (s.tune == TuneState::Running)
        return "AUTOTUNE EN MARCHA";
    if (s.phase == Phase::Preheat)
        return s.program.combined() ? "ESPERANDO TEMPERATURA" : "CALENTANDO";
    if (s.phase == Phase::Running)
        return phaseName(s.phase);
    if (s.cooling)
        return "ENFRIANDO";
    return phaseName(s.phase);
}

// Resumen de fallas del ciclo: solo el total cuando son todas de sensor.
inline void appendPlainFaults(ReportText& out, const CycleFaults& counts)
{
    const unsigned long sensor = counts.sensor, overheat = counts.overheat,
                        storage = counts.storage, system = counts.system;
    if (!(sensor + overheat + storage + system))
        return;
    if (sensor && !overheat && !storage && !system)
    {
        out.append("\nFallas del ciclo: %lu, todas de sensor.", sensor);
        return;
    }
    char parts[150]{};
    size_t used = 0;
    const auto part = [&](const char* name, unsigned long value) {
        if (value && used < sizeof(parts) - 1)
            used += (size_t)snprintf(parts + used, sizeof(parts) - used, "%s%s %lu",
                                     used ? ", " : "", name, value);
    };
    part("sensor", sensor);
    part("sobretemperatura", overheat);
    part("memoria", storage);
    part("sistema", system);
    out.append("\nFallas del ciclo: %lu (%s).", sensor + overheat + storage + system, parts);
}

// Informe de estado en lenguaje llano. El detalle tecnico lo agrega el bot solo con /debug.
inline void plainReport(ReportText& out, const Snapshot& s, bool includeCycleFaults)
{
    char temperature[20];
    if (s.sensorOK)
        snprintf(temperature, sizeof(temperature), "%.1f C", s.actual);
    else
        snprintf(temperature, sizeof(temperature), "sin lectura");
    const bool program = s.program.combined();
    const int target = s.tune == TuneState::Running ? (int)s.tuneTarget : s.temp;
    const unsigned long minutes = s.elapsedMs / 60000u;
    const unsigned long left = (uint32_t)s.hours * 60u > minutes
                                   ? (uint32_t)s.hours * 60u - minutes : 0;
    out.append("Estado: %s\nTemperatura: %s / objetivo %d C", plainState(s), temperature, target);
    if (program)
    {
        const auto& step = s.program.steps[s.program.index];
        out.append("\nPrograma: P%02ld%s%.8s, paso %lu de %lu (%c: %d C, %d h)",
                   (long)s.program.selected + 1, *s.programName ? " " : "", s.programName,
                   (unsigned long)s.program.index + 1, (unsigned long)s.program.count,
                   'A' + (int)step.slot, (int)step.temp, (int)step.hours);
    }

    if (s.phase == Phase::Preheat)
    {
        // La espera no cuenta para el ciclo: se informa cuanto lleva y que la corta.
        const bool cooling = program && s.program.wait == 2;
        const char* up = "El tiempo del paso empieza a contar al llegar a %d C.";
        const char* down = "El tiempo del paso empieza a contar al bajar a %d C.";
        const char* until = !program ? "El tiempo del ciclo empieza a contar al llegar a %d C."
                                     : cooling ? down : up;
        if (!program)
            out.append("\nDuracion: %d h", s.hours);
        out.append("\nLleva %s: %02lu:%02lu h. ", cooling ? "enfriando" : "calentando",
                   (unsigned long)(s.preheatMs / 3600000u),
                   (unsigned long)(s.preheatMs / 60000u % 60u));
        out.append(until, target);
    }
    else if (s.phase == Phase::Running && program)
    {
        out.append("\nPaso: %02lu:%02lu h de %d h (quedan %02lu:%02lu h)", minutes / 60,
                   minutes % 60, s.hours, left / 60, left % 60);
        const uint64_t remain = s.program.totalMs() - s.program.passedMs(s.elapsedMs);
        const uint64_t pending = remain / 60000u + (remain % 60000u ? 1 : 0);
        out.append("\nQuedan del programa: %02llu:%02llu h de mantenimiento, mas las esperas de "
                   "temperatura.",
                   (unsigned long long)(pending / 60), (unsigned long long)(pending % 60));
    }
    else
        out.append("\nDuracion: %d h\nTranscurrido: %02lu:%02lu h\nRestante: %02lu:%02lu h",
                   s.hours, minutes / 60, minutes % 60, left / 60, left % 60);

    out.append("\nResistencia: %s\nVentilador: %s\nReloj: %s", s.relay ? "Encendida" : "Apagada",
               s.fan ? "Encendido" : "Apagado", s.rtcOK ? "OK" : "SIN HORA");
    if (s.tune == TuneState::Running)
        out.append("\nAutotune: en marcha a %lu C, lleva %lu:%02lu de 45 min.",
                   (unsigned long)s.tuneTarget, (unsigned long)(s.tuneElapsed / 60000u),
                   (unsigned long)(s.tuneElapsed / 1000u % 60u));
    else if (s.tune == TuneState::Ready)
        out.append("\nAutotune: LISTO. Revisar y Guardar en CFG > PID-Autotune; no inicia el "
                   "ciclo.");
    else if (s.tune != TuneState::None)
        out.append("\nAutotune: %s. Consultar CFG > PID-Autotune.", tuneName(s.tune));
    if (s.cooling && !fault(s.phase))
        out.append("\nEnfriando: el ventilador sigue hasta bajar de 35 C (maximo 20 min). "
                   "/iniciar comienza un ciclo nuevo.");
    if (s.phase == Phase::SensorFault)
    {
        if (s.sensorObserving)
            out.append("\nFalla de sensor: resistencia apagada. El ciclo se retoma solo cuando el "
                       "sensor se estabiliza; /detener cancela esa reanudacion.");
        else if (s.sensorRecovered)
            out.append("\nSensor recuperado. Vuelve a PARADO automaticamente, sin iniciar; "
                       "/reset_sensor lo reconoce ya.");
        else
            out.append("\nFalla de sensor: resistencia apagada; se recupera solo al confirmar 3 "
                       "lecturas estables.");
    }
    else if (s.phase == Phase::Overheat)
        out.append("\nSobretemperatura enclavada: se reconoce solo con RESET en el LCD.");
    else if (s.phase == Phase::StorageFault)
        out.append("\nError de memoria: no se puede iniciar hasta resolver el problema de "
                   "guardado. El detalle tecnico aparece con /debug.");
    else if (s.phase == Phase::SystemFault)
        out.append("\nError de sistema: en el LCD elegi RESET y confirma Si. El detalle tecnico "
                   "aparece con /debug.");
    if (s.stoppedCycle)
        out.append("\nCiclo detenido a las %02lu:%02lu h de %d h. /resumir sigue desde ahi.",
                   minutes / 60, minutes % 60, s.hours);
    if (includeCycleFaults)
        appendPlainFaults(out, s.cycleFaults);
}
