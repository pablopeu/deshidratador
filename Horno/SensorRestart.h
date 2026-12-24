#pragma once
#include "Oven.h"

enum class SensorRestartResult
{
    Started,
    SensorNotReady,
    NoSuspendedCycle,
    Interlocked,
    StorageFailed,
    Reset
};

template <typename Reserve, typename Save>
SensorRestartResult restartStoppedCycle(Oven& oven, uint32_t now, bool hardwareOK,
                                       Reserve reserve, Save save)
{
    if (!active(oven.stoppedPhase))
        return SensorRestartResult::NoSuspendedCycle;
    if (!oven.stoppedCycleReady(now))
        return SensorRestartResult::SensorNotReady;
    if (!hardwareOK || !reserve())
        return SensorRestartResult::Interlocked;
    if (!oven.resumeStoppedCycle(now))
        return SensorRestartResult::SensorNotReady;
    if (!save())
    {
        oven.fail(Phase::StorageFault, now);
        return SensorRestartResult::StorageFailed;
    }
    return SensorRestartResult::Started;
}

// Solo control lo ejecuta. Mantener la reserva OTA hasta terminar o conciliar el rechazo.
// El callback guarda la fase y el contador retomados antes de habilitar el GPIO.
template <typename Reserve, typename Save>
SensorRestartResult restartSensorCycle(Oven& oven, uint32_t now, bool hardwareOK,
                                      Reserve reserve, Save save)
{
    if (!oven.sensorRestartReady(now))
        return SensorRestartResult::SensorNotReady;
    if (!active(oven.suspendedPhase))
        return SensorRestartResult::NoSuspendedCycle;
    if (!hardwareOK || !reserve())
        return SensorRestartResult::Interlocked;
    if (!oven.resumeSensorCycle(now))
        return SensorRestartResult::SensorNotReady;
    if (!save())
    {
        oven.fail(Phase::StorageFault, now);
        return SensorRestartResult::StorageFailed;
    }
    return SensorRestartResult::Started;
}

// Reset explicito: solo sensor recuperado, guarda Idle y nunca inicia por si mismo.
template <typename Reserve, typename Save>
SensorRestartResult resetSensorFault(Oven& oven, uint32_t now, bool hardwareOK,
                                    Reserve reserve, Save save)
{
    if (!oven.sensorRestartReady(now))
        return SensorRestartResult::SensorNotReady;
    if (!hardwareOK || !reserve())
        return SensorRestartResult::Interlocked;
    if (!oven.acknowledge(now))
        return SensorRestartResult::SensorNotReady;
    if (!save())
    {
        oven.fail(Phase::StorageFault, now);
        return SensorRestartResult::StorageFailed;
    }
    return SensorRestartResult::Reset;
}

// Retomar solo el ciclo identificado, incluso si la pausa por sensor fue larga.
template <typename Reserve, typename Save>
SensorRestartResult recoverSensorAutomatically(Oven& oven, uint32_t now, bool hardwareOK,
                                             Reserve reserve, Save save)
{
    if (!oven.sensorObserving())
        return SensorRestartResult::SensorNotReady;
    return restartSensorCycle(oven, now, hardwareOK, reserve, save);
}

// Falla de sensor sin ciclo suspendido: al confirmar lecturas estables vuelve a Idle.
// No inicia nada, conserva una parada guardada y verifica NVS y reserva antes de guardar.
template <typename Reserve, typename Save>
SensorRestartResult recoverIdleSensorAutomatically(Oven& oven, uint32_t now, bool hardwareOK,
                                                   Reserve reserve, Save save)
{
    if (oven.sensorObserving() || !oven.sensorRestartReady(now))
        return SensorRestartResult::SensorNotReady;
    if (!hardwareOK || !reserve())
        return SensorRestartResult::Interlocked;
    if (!oven.recoverIdleSensor(now))
        return SensorRestartResult::SensorNotReady;
    if (!save())
    {
        oven.fail(Phase::StorageFault, now);
        return SensorRestartResult::StorageFailed;
    }
    return SensorRestartResult::Reset;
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
        if (announced || oven.sensorObserving() || !oven.sensorRestartReady(now))
            return false;
        announced = true;
        return true;
    }
};
