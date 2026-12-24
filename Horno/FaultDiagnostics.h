#pragma once
#include "Oven.h"
#include <stdio.h>  // Biblioteca estandar C++

enum class FaultCause : uint8_t
{
    None, Restored, UnexpectedReset, WatchdogReset, PanicReset, Watchdog, Encoder, StorageOpen,
    ControlRead, RunRead, LibraryRead, RunWrite, LibraryWrite, ControlWrite, TuneInterlock
};

inline const char* faultCauseText(FaultCause cause)
{
    switch (cause)
    {
        case FaultCause::WatchdogReset: return "reinicio por watchdog con ciclo activo o suspendido";
        case FaultCause::PanicReset: return "reinicio por excepcion con ciclo activo o suspendido";
        case FaultCause::Restored: return "bloqueo guardado, causa original no registrada";
        case FaultCause::UnexpectedReset: return "reinicio anormal con ciclo activo o suspendido";
        case FaultCause::Watchdog: return "watchdog del control no disponible";
        case FaultCause::Encoder: return "no arranco la tarea del encoder";
        case FaultCause::StorageOpen: return "no se pudo abrir NVS";
        case FaultCause::ControlRead: return "configuracion PI/PID invalida o ilegible";
        case FaultCause::RunRead: return "registro de ciclo invalido o migracion fallida";
        case FaultCause::LibraryRead: return "biblioteca invalida o ilegible";
        case FaultCause::RunWrite: return "fallo al guardar o verificar el ciclo";
        case FaultCause::LibraryWrite: return "fallo al guardar o verificar la biblioteca";
        case FaultCause::ControlWrite: return "fallo al guardar o verificar PI/PID";
        case FaultCause::TuneInterlock: return "conflicto con OTA durante autotune";
        default: return "";
    }
}

inline void describeFault(char* out, size_t size, Phase phase, FaultCause cause, int bootReason,
                          bool fresh, float actual, SensorIssue issue = SensorIssue::Unknown,
                          float trigger = NAN)
{
    if (phase == Phase::SystemFault || phase == Phase::StorageFault)
        snprintf(out, size, "%s: %s. Motivo del ultimo arranque: %d.", phaseName(phase),
                 faultCauseText(cause == FaultCause::None ? FaultCause::Restored : cause), bootReason);
    else if (phase == Phase::Overheat && isfinite(trigger))
    {
        if (fresh)
            snprintf(out, size, "EXCESO TEMP: disparo a %.1f C (limite %d C). Lectura actual: %.1f C.",
                     trigger, (int)cfg::HIGH_LIMIT, actual);
        else
            snprintf(out, size, "EXCESO TEMP: disparo a %.1f C (limite %d C). Sin lectura fresca.",
                     trigger, (int)cfg::HIGH_LIMIT);
    }
    else if (phase == Phase::Overheat && fresh)
        snprintf(out, size, "EXCESO TEMP: limite alcanzado (%d C). Lectura actual: %.1f C.", (int)cfg::HIGH_LIMIT, actual);
    else if (phase == Phase::Overheat)
        snprintf(out, size, "EXCESO TEMP: limite de %d C alcanzado.", (int)cfg::HIGH_LIMIT);
    else if (phase == Phase::SensorFault)
        snprintf(out, size, "ERROR SENSOR: %s%s.", sensorIssueText(issue),
                 fresh ? "; lectura recuperada" : "");
}

enum class SystemReset : uint8_t { Unavailable, Storage, Watchdog, Encoder, Sensor, Busy, Cleared };

template <class Reserve, class Save>
SystemReset acknowledgeSystem(Oven& oven, uint32_t now, bool storageOK, bool watchdogOK,
                             bool inputOK, bool heater, bool fan, Reserve reserve, Save save)
{
    if (oven.phase != Phase::SystemFault)
        return SystemReset::Unavailable;
    if (!storageOK)
        return SystemReset::Storage;
    if (!watchdogOK)
        return SystemReset::Watchdog;
    if (!inputOK)
        return SystemReset::Encoder;
    if (!oven.fresh(now) || oven.actual >= cfg::HIGH_LIMIT - 2 ||
        oven.sensorStableReadings < cfg::SENSOR_RECOVERY_READINGS ||
        now - oven.sensorStableSince < cfg::SENSOR_RECOVERY_MS)
        return SystemReset::Sensor;
    if (heater || fan || oven.ventilation.cooling() || !reserve())
        return SystemReset::Busy;

    // Guardar la copia sin liberar la fase del controlador antes de verificar NVS.
    Oven candidate = oven;
    candidate.change(Phase::Idle, now);
    if (!save(candidate))
    {
        oven.fail(Phase::StorageFault, now);
        return SystemReset::Storage;
    }
    candidate.dirty = false;
    oven = candidate;
    return SystemReset::Cleared;
}
