#pragma once
#include "Config.h"
#include <math.h>  // C/C++ standard library (no Arduino library to install)

// Enfriamiento acotado, sin agregar fases al registro termico ni tiempo al ciclo.
class Ventilation
{
    bool pending = false, low = false;
    uint32_t since = 0, lowSince = 0, lastUpdate = 0;

   public:
    enum class End
    {
        None,
        Temperature,
        Timeout,
        Cancelled
    };
    End end = End::None;

    bool cooling() const
    {
        return pending;
    }

    uint32_t elapsed(uint32_t now) const
    {
        return now - since;
    }

    void start(uint32_t now)
    {
        pending = true;
        low = false;
        since = lastUpdate = now;
        end = End::None;
    }

    void cancel()
    {
        if (pending)
            end = End::Cancelled;
        pending = low = false;
    }

    void tick(uint32_t now, float actual, bool fresh)
    {
        if (!pending)
            return;
        if (now - lastUpdate > cfg::SENSOR_TIMEOUT_MS)
            low = false;
        lastUpdate = now;
        if (now - since >= cfg::COOLDOWN_MAX_MS)
        {
            pending = false;
            end = End::Timeout;
            return;
        }
        if (!fresh || !isfinite(actual) || actual > cfg::COOLDOWN_TEMP)
            low = false;
        else if (!low)
        {
            low = true;
            lowSince = now;
        }
        else if (now - lowSince >= cfg::COOLDOWN_STABLE_MS)
        {
            pending = false;
            end = End::Temperature;
        }
    }
};
