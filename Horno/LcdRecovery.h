#pragma once
#include <stdint.h>  // Biblioteca estandar C++

// Agrupar conmutaciones cercanas. Los pulsos normales del SSR no rearman la espera.
class LcdRecovery
{
    uint32_t switchedAt = 0;
    bool fanSeen = false, heaterSeen = false, pending = false;
    bool wasOperating = false, fanWasOn = false;

public:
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

    bool due(uint32_t now)
    {
        if (!pending || now - switchedAt < 300)
            return false;
        pending = false;
        return true;
    }
};
