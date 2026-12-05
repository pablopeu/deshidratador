#pragma once
#include "Oven.h"

// Politica comun al firmware y pruebas nativas. No mide contactos ni flujo de aire.
struct Outputs
{
    bool heater = false, fan = false;
};

inline bool mayReleaseControl(const Oven& oven, const Outputs& physical)
{
    return !active(oven.phase) && !oven.tune.running() && !oven.ventilation.cooling() &&
           !physical.heater && !physical.fan;
}

inline Outputs requestedOutputs(const Oven& oven, uint32_t now, bool storageOK,
                                bool watchdogOK, bool ota)
{
    if (!storageOK || !watchdogOK || ota)
        return {};
    const bool cooling = oven.ventilation.cooling() &&
                         (oven.phase == Phase::Idle || oven.phase == Phase::Done ||
                          oven.phase == Phase::SensorFault);
    const bool operating = active(oven.phase) || oven.tune.running();
    const bool fan = cooling || (operating && oven.fresh(now));
    const bool heat = fan && operating && oven.relay && oven.fresh(now) &&
                      !oven.dirty && !oven.stepPending;
    return {heat, fan};
}

// Primero quitar calor; antes de permitir calor, ordenar ventilador ON.
template <class Heater, class Fan>
void driveOutputs(Outputs desired, Outputs& physical, Heater writeHeater, Fan writeFan)
{
    desired.heater = desired.heater && desired.fan;
    if (physical.heater && !desired.heater)
    {
        writeHeater(false);
        physical.heater = false;
    }
    if (physical.fan != desired.fan)
    {
        writeFan(desired.fan);
        physical.fan = desired.fan;
    }
    if (physical.heater != desired.heater)
    {
        writeHeater(desired.heater);
        physical.heater = desired.heater;
    }
}
