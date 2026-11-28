#pragma once
#include <stdint.h>

// Politica de reconexion STA independiente de la fase termica.
class StationRetry
{
    uint32_t interval;
    uint32_t last;
public:
    StationRetry(uint32_t intervalMs, uint32_t now) : interval(intervalMs), last(now) {}

    bool due(uint32_t now, bool online, bool portal)
    {
        if (online || portal)
        {
            last = now;
            return false;
        }
        if (now - last < interval)
            return false;
        last = now;
        return true;
    }
};
