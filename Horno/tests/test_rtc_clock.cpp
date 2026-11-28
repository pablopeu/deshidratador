#include "../RtcClock.h"
#include <cassert>
#include <climits>
#include <cstdio>
#include <cstring>
#include <initializer_list>

int main()
{
    for (ClockFields date : {ClockFields{2026, 11, 28, 9, 5}, {2026, 11, 28, 18, 5},
                            {2024, 2, 29, 0, 5}, {2038, 1, 19, 23, 59}, {2098, 12, 31, 23, 59}})
    {
        int minutes = clockUTCMinutes(date);
        assert(minutes > 0 && validClockMinutes(minutes));
        ClockFields restored = localClockFields((uint32_t)minutes * 60);
        assert(restored.year == date.year && restored.month == date.month && restored.day == date.day);
        assert(restored.hour == date.hour && restored.minute == date.minute);
    }
    // 2026-01-01 23:59 local corresponde a 2026-01-02 02:59 UTC.
    int minutes = clockUTCMinutes({2026, 1, 1, 23, 59});
    time_t utc = (uint32_t)minutes * 60;
    tm parts{};
    gmtime_r(&utc, &parts);
    assert(parts.tm_year == 126 && parts.tm_mon == 0 && parts.tm_mday == 2);
    assert(parts.tm_hour == 2 && parts.tm_min == 59);
    puts("PASS local RTC and UTC conversion including midnight, leap day and post-2038 dates");

    assert(clockUTCMinutes({2025, 2, 29, 9, 0}) == -1);
    assert(clockUTCMinutes({2026, 4, 31, 9, 0}) == -1);
    assert(clockUTCMinutes({2026, 0, 1, 9, 0}) == -1);
    assert(clockUTCMinutes({2026, 1, 0, 9, 0}) == -1);
    assert(clockUTCMinutes({2026, 1, 1, 24, 0}) == -1);
    assert(clockUTCMinutes({2026, 1, 1, 0, 60}) == -1);
    assert(!validClockMinutes(-1) && !validClockMinutes(INT_MAX));
    assert(clockMonthDays(2024, 2) == 29 && clockMonthDays(2025, 2) == 28);
    char formatted[6];
    formatClock(0, formatted);
    assert(!strcmp(formatted, "--:--"));
    formatClock((uint32_t)clockUTCMinutes({2026, 1, 1, 9, 5}) * 60, formatted);
    assert(!strcmp(formatted, "9:05"));
    puts("PASS RTC input validation and hour formatting without leading zero");

    const uint32_t now = (uint32_t)minutes * 60;
    assert(!clockNeedsSync(true, true, now, now + 3600));
    assert(!clockNeedsSync(true, false, 0, now));
    assert(!clockNeedsSync(false, true, now, 0));
    assert(!clockNeedsSync(false, true, now, now + 5));
    assert(clockNeedsSync(false, true, now, now + 6));
    assert(clockNeedsSync(false, true, now, now - 6));
    assert(clockNeedsSync(false, false, 0, now));
    puts("PASS manual RTC setting survives NTP corrections; automatic mode still recovers invalid RTC");
}
