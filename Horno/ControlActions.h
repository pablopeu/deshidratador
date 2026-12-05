#pragma once
#include "Oven.h"

enum class ControlResult
{
    Started,
    Saved,
    Active,
    SensorNotReady,
    NoCalibration,
    Interlocked,
    StorageFailed
};

// Contrato comun a INO y pruebas: reserva atomica antes de permitir excitacion.
template <class Reserve>
ControlResult startControlTune(Oven& oven, uint32_t now, int target, bool healthy, Reserve reserve)
{
    if (active(oven.phase) || fault(oven.phase) || oven.ventilation.cooling() || oven.tune.running())
        return ControlResult::Active;
    if (!healthy || !reserve())
        return ControlResult::Interlocked;
    return oven.startAutotune(now, target) ? ControlResult::Started : ControlResult::SensorNotReady;
}

// Solo inactivo; Guardar no inicia. Un resultado fallido nunca sustituye parametros en RAM.
template <class Reserve, class Save>
ControlResult saveController(Oven& oven, uint32_t now, int mode, bool healthy,
                             Reserve reserve, Save save)
{
    if (active(oven.phase) || fault(oven.phase) || oven.tune.running())
        return ControlResult::Active;
    auto candidate = oven.tune.state == TuneState::Ready ? oven.tune.result : oven.control;
    candidate.mode = (ControlMode)mode;
    if (mode < 0 || mode > (int)ControlMode::Pid || !candidate.valid())
        return ControlResult::NoCalibration;
    if (!healthy || (!oven.ventilation.cooling() && !reserve()))
        return ControlResult::Interlocked;
    if (!save(candidate))
    {
        oven.fail(Phase::StorageFault, now);
        return ControlResult::StorageFailed;
    }
    oven.control = candidate;
    oven.regulator.reset(now);
    if (oven.tune.state == TuneState::Ready)
        oven.tune.state = TuneState::Saved;
    return ControlResult::Saved;
}
