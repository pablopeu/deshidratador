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
// No inicia nada ni habilita calor, asi que no toma la reserva de control: durante el
// enfriamiento ya es del control y exigirla demoraba la recuperacion hasta que terminara.
// Solo exige que no haya OTA en curso; conserva una parada guardada y verifica el guardado.
template <typename Clear, typename Save>
SensorRestartResult recoverIdleSensorAutomatically(Oven& oven, uint32_t now, bool hardwareOK,
                                                   Clear clear, Save save)
{
    if (oven.sensorObserving() || !oven.sensorRestartReady(now))
        return SensorRestartResult::SensorNotReady;
    if (!hardwareOK || !clear())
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

// Falla de sensor sin ciclo: se recupera sola, asi que sin /debug solo merece aviso si
// persiste. Con /debug se informa al entrar. Si la falla se aviso, la recuperacion tambien.
class IdleFaultNotice
{
    static constexpr uint32_t GraceMs = 60000;
    uint32_t since = 0;
    bool pending = false, reported = false;

   public:
    void enter(uint32_t now)
    {
        since = now;
        pending = true;
        reported = false;
    }
    bool active() const
    {
        return pending;
    }
    bool due(uint32_t now, bool debug)
    {
        if (!pending || reported || (!debug && now - since < GraceMs))
            return false;
        reported = true;
        return true;
    }
    bool reportedAlready() const
    {
        return reported;
    }
    // Cerrar al salir de SensorFault: devuelve si la falla llego a avisarse.
    bool leave()
    {
        pending = false;
        const bool wasReported = reported;
        reported = false;
        return wasReported;
    }
};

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
