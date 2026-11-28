#pragma once
#include "Config.h"
#include <time.h>  // C/C++ standard library
#include <stdio.h>  // C/C++ standard library

constexpr uint32_t CLOCK_MIN_STAMP = 1704067200u;  // 2024-01-01 UTC
constexpr uint32_t CLOCK_MAX_STAMP = 4102444800u;  // 2100-01-01 UTC, exclusivo

struct ClockFields
{
    int year = 2024, month = 1, day = 1, hour = 0, minute = 0;
};

inline bool validClockStamp(uint32_t stamp)
{
    return stamp >= CLOCK_MIN_STAMP && stamp < CLOCK_MAX_STAMP;
}

inline bool clockNeedsSync(bool manual, bool rtcOK, uint32_t rtcStamp, int64_t systemStamp)
{
    return !manual && systemStamp >= CLOCK_MIN_STAMP && systemStamp < CLOCK_MAX_STAMP &&
           (!rtcOK || systemStamp - rtcStamp > 5 || (int64_t)rtcStamp - systemStamp > 5);
}

inline bool clockLeapYear(int year)
{
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

inline int clockMonthDays(int year, int month)
{
    const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12)
        return 0;
    return days[month - 1] + (month == 2 && clockLeapYear(year) ? 1 : 0);
}

inline ClockFields localClockFields(uint32_t utcStamp)
{
    if (!validClockStamp(utcStamp))
        return {};
    const time_t local = (int64_t)utcStamp + cfg::LOCAL_UTC_OFFSET_SECONDS;
    tm parts{};
    if (!gmtime_r(&local, &parts))
        return {};
    return {parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min};
}

// El mensaje local usa minutos UTC: cabe en int incluso despues de 2038.
// Fecha local hasta 2098 para que UTC permanezca dentro del DS3231 (2000..2099).
inline int clockUTCMinutes(const ClockFields& local)
{
    if (local.year < 2024 || local.year > 2098 || local.month < 1 || local.month > 12 ||
        local.day < 1 || local.day > clockMonthDays(local.year, local.month) ||
        local.hour < 0 || local.hour > 23 || local.minute < 0 || local.minute > 59)
        return -1;
    int64_t days = 0;
    for (int year = 1970; year < local.year; ++year)
        days += clockLeapYear(year) ? 366 : 365;
    for (int month = 1; month < local.month; ++month)
        days += clockMonthDays(local.year, month);
    days += local.day - 1;
    const int64_t utc = days * 86400 + local.hour * 3600 + local.minute * 60 -
                        cfg::LOCAL_UTC_OFFSET_SECONDS;
    return utc >= CLOCK_MIN_STAMP && utc < CLOCK_MAX_STAMP ? (int)(utc / 60) : -1;
}

inline bool validClockMinutes(int value)
{
    const int64_t stamp = (int64_t)value * 60;
    return stamp >= CLOCK_MIN_STAMP && stamp < CLOCK_MAX_STAMP &&
           clockUTCMinutes(localClockFields((uint32_t)stamp)) == value;
}

inline void formatClock(uint32_t utcStamp, char (&out)[6])
{
    if (!validClockStamp(utcStamp))
    {
        snprintf(out, sizeof(out), "--:--");
        return;
    }
    const ClockFields local = localClockFields(utcStamp);
    snprintf(out, sizeof(out), "%d:%02d", local.hour, local.minute);
}
