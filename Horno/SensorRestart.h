#pragma once
#include "Oven.h"

enum class SensorRestartResult
{
    Started,
    SensorNotReady,
    ProgramChanged,
    Interlocked,
    StorageFailed
};

// Solo control lo ejecuta. Mantener la reserva OTA hasta terminar o conciliar el rechazo.
// El callback de guardado escribe/relee run-v2 y nunca habilita el GPIO antes de volver.
template <typename Reserve, typename Save>
SensorRestartResult restartSensorCycle(Oven& oven, const ProgramLibrary& library, uint32_t now,
                                      bool hardwareOK, Reserve reserve, Save save)
{
    if (!oven.sensorRestartReady(now))
        return SensorRestartResult::SensorNotReady;
    if (!oven.selectionCurrent(library))
        return SensorRestartResult::ProgramChanged;
    if (!hardwareOK || !reserve())
        return SensorRestartResult::Interlocked;
    if (!oven.acknowledge(now))
        return SensorRestartResult::SensorNotReady;
    if (!save())
    {
        oven.fail(Phase::StorageFault, now);
        return SensorRestartResult::StorageFailed;
    }
    if (!oven.start(now))
        return SensorRestartResult::SensorNotReady;
    if (!save())
    {
        oven.fail(Phase::StorageFault, now);
        return SensorRestartResult::StorageFailed;
    }
    return SensorRestartResult::Started;
}

// Una notificacion por enclavamiento/arranque; lecturas repetidas no generan una tormenta.
class SensorRecoveryNotice
{
    bool announced = false;

   public:
    bool poll(const Oven& oven, uint32_t now)
    {
        if (oven.phase != Phase::SensorFault)
            announced = false;
        if (announced || !oven.sensorRestartReady(now))
            return false;
        announced = true;
        return true;
    }
};
