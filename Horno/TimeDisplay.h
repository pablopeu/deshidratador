#pragma once
#include "Oven.h"
#include "RtcClock.h"
#include <string.h>  // C/C++ standard library

enum class TimeView : uint8_t
{
    Elapsed,
    Remaining,
    Finish
};

inline bool validTimeView(int value)
{
    return value >= 0 && value <= (int)TimeView::Finish;
}

template <typename Storage>
TimeView readTimeView(Storage& storage)
{
    const uint8_t value = storage.getUChar("time-view", (uint8_t)TimeView::Elapsed);
    return validTimeView(value) ? (TimeView)value : TimeView::Elapsed;
}

template <typename Storage>
bool writeTimeView(Storage& storage, int value)
{
    return validTimeView(value) && storage.putUChar("time-view", (uint8_t)value) == 1 &&
           storage.getUChar("time-view", 255) == value;
}

inline void formatDuration(uint32_t ms, bool roundUp, char (&out)[6])
{
    uint32_t minutes = ms / 60000u;
    if (roundUp && ms % 60000u)
        ++minutes;
    if (minutes > 5999)
        minutes = 5999;
    const unsigned hour = minutes / 60, minute = minutes % 60;
    out[0] = '0' + hour / 10;
    out[1] = '0' + hour % 10;
    out[2] = ':';
    out[3] = '0' + minute / 10;
    out[4] = '0' + minute % 10;
    out[5] = 0;
}

// Solo presentacion: el contador sigue siendo millis(), no la diferencia entre horas RTC.
inline void formatCycleTime(TimeView view, Phase phase, uint32_t durationMs, uint32_t elapsedMs,
                            bool rtcOK, uint32_t rtcStamp, char (&label)[5], char (&value)[6])
{
    const uint32_t remaining = elapsedMs < durationMs ? durationMs - elapsedMs : 0;
    if (view == TimeView::Remaining)
    {
        strcpy(label, "Res:");
        formatDuration(remaining, true, value);
    }
    else if (view == TimeView::Finish)
    {
        strcpy(label, "Fin:");
        strcpy(value, "--:--");
        // No inventar el fin mientras precalienta, esta parado o hay una falla.
        if (phase != Phase::Running || !rtcOK || !validClockStamp(rtcStamp))
            return;
        const uint64_t end = (uint64_t)rtcStamp + ((uint64_t)remaining + 999) / 1000;
        if (end >= CLOCK_MAX_STAMP)
            return;
        formatClock((uint32_t)end, value);
        const int64_t today = ((int64_t)rtcStamp + cfg::LOCAL_UTC_OFFSET_SECONDS) / 86400;
        const int64_t endDay = ((int64_t)end + cfg::LOCAL_UTC_OFFSET_SECONDS) / 86400;
        if (endDay > today)
        {
            label[0] = 'F';
            label[1] = '+';
            label[2] = '0' + (endDay - today > 9 ? 9 : endDay - today);
        }
    }
    else
    {
        strcpy(label, "Pas:");
        formatDuration(elapsedMs, false, value);
    }
}
