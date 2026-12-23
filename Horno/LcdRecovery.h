#pragma once
#include <stdint.h>  // Biblioteca estandar C++

// Un intento por salida y operacion. Los pulsos siguientes no rearman la espera.
class LcdRecovery
{
    uint32_t switchedAt = 0;
    bool fanSeen = false, heaterSeen = false, pending = false;

public:
    void observe(uint32_t now, bool operating, bool fan, bool heater)
    {
        if (!operating)
        {
            fanSeen = heaterSeen = pending = false;
            return;
        }
        if ((fan && !fanSeen) || (heater && !heaterSeen))
        {
            pending = true;
            switchedAt = now;
        }
        fanSeen |= fan;
        heaterSeen |= heater;
    }

    bool due(uint32_t now)
    {
        if (!pending || now - switchedAt < 300)
            return false;
        pending = false;
        return true;
    }
};
