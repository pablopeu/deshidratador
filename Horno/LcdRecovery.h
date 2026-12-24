#pragma once
#include <stdint.h>  // Biblioteca estandar C++

// Agrupar conmutaciones cercanas. Los pulsos normales del SSR no rearman la espera.
class LcdRecovery
{
    static constexpr uint32_t InputQuietMs = 180;
    static constexpr uint32_t InputRecoveryMs = 15000;
    static constexpr uint32_t PeriodicMs = 300000;
    static constexpr uint32_t HeaterPeriodicMs = 90000;
    static constexpr uint32_t SwitchQuietMs = 650;
    uint32_t switchedAt = 0;
    uint32_t lastInput = 0, lastRecovery = 0;
    bool fanSeen = false, heaterSeen = false, pending = false;
    bool wasOperating = false, fanWasOn = false;
    bool inputPending = false;
    bool heaterOn = false;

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
        heaterOn = heater;
    }

    bool due(uint32_t now)
    {
        if (pending)
        {
            if (now - switchedAt < SwitchQuietMs)
                return false;
            pending = false;
            return true;
        }
        const uint32_t sinceRecovery = now - lastRecovery;
        const uint32_t periodic = heaterOn ? HeaterPeriodicMs : PeriodicMs;
        return now - lastInput >= InputQuietMs &&
               (sinceRecovery >= periodic || (inputPending && sinceRecovery >= InputRecoveryMs));
    }
};
