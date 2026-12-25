#pragma once
#include <stdint.h>  // Biblioteca estandar C++

// Agrupar conmutaciones cercanas. Los pulsos normales del SSR no rearman la espera.
class LcdRecovery
{
    static constexpr uint32_t InputQuietMs = 180;
    static constexpr uint32_t InputRecoveryMs = 15000;
    static constexpr uint32_t SwitchQuietMs = 650;
    uint32_t switchedAt = 0;
    uint32_t lastInput = 0, lastRecovery = 0;
    bool fanSeen = false, heaterSeen = false, pending = false;
    bool wasOperating = false, fanWasOn = false;
    bool inputPending = false;

public:
    void input(uint32_t now)
    {
        lastInput = now;
        inputPending = true;
    }

    void finished(uint32_t now)
    {
        lastRecovery = now;
        inputPending = false;
    }

    void observe(uint32_t now, bool operating, bool fan, bool heater)
    {
        const bool firstOn = operating && ((fan && !fanSeen) || (heater && !heaterSeen));
        const bool ended = wasOperating && !operating;
        const bool fanStopped = fanWasOn && !fan;
        if (firstOn || ended || fanStopped)
        {
            pending = true;
            switchedAt = now;
        }
        fanSeen = operating && (fanSeen || fan);
        heaterSeen = operating && (heaterSeen || heater);
        wasOperating = operating;
        fanWasOn = fan;
    }

    // Desde 2.0.15 no hay recuperacion periodica: prueba de campo de si el bus a 50 kHz
    // alcanza por si solo. Quedan las conmutaciones de ciclo, el mando del encoder y
    // los errores de transmision, que solicitan la recuperacion desde Display.
    bool due(uint32_t now)
    {
        if (pending)
        {
            if (now - switchedAt < SwitchQuietMs)
                return false;
            pending = false;
            return true;
        }
        return inputPending && now - lastInput >= InputQuietMs &&
               now - lastRecovery >= InputRecoveryMs;
    }
};
