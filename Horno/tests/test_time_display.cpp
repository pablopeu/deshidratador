#include "../TimeDisplay.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

struct ViewStorage
{
    bool present = false, failWrite = false, badRead = false;
    uint8_t value = 0;
    unsigned writes = 0;
    uint8_t getUChar(const char*, uint8_t fallback)
    {
        return badRead ? 255 : present ? value : fallback;
    }
    size_t putUChar(const char*, uint8_t next)
    {
        ++writes;
        if (failWrite)
            return 0;
        present = true;
        value = next;
        return 1;
    }
};

int main()
{
    char label[5], value[6];
    constexpr uint32_t duration = 8 * 3600000u;
    formatCycleTime(TimeView::Elapsed, Phase::Running, duration, 5400123, false, 0, label, value);
    assert(!strcmp(label, "Pas:") && !strcmp(value, "01:30"));
    formatCycleTime(TimeView::Remaining, Phase::Running, duration, 5400123, false, 0, label, value);
    assert(!strcmp(label, "Res:") && !strcmp(value, "06:30"));
    formatCycleTime(TimeView::Remaining, Phase::Running, duration, duration - 1, false, 0, label, value);
    assert(!strcmp(value, "00:01"));
    formatCycleTime(TimeView::Remaining, Phase::Done, duration, duration, false, 0, label, value);
    assert(!strcmp(value, "00:00"));
    formatCycleTime(TimeView::Remaining, Phase::Done, duration, duration + 1000, false, 0, label, value);
    assert(!strcmp(value, "00:00"));
    formatCycleTime(TimeView::Remaining, Phase::Preheat, duration, 0, false, 0, label, value);
    assert(!strcmp(value, "08:00"));
    puts("PASS elapsed and countdown formatting, rounding, preheat and completion without underflow");

    uint32_t now = (uint32_t)clockUTCMinutes({2026, 11, 28, 9, 0}) * 60;
    formatCycleTime(TimeView::Finish, Phase::Running, 2 * 3600000u, 1800000, true, now, label, value);
    assert(!strcmp(label, "Fin:") && !strcmp(value, "10:30"));
    now = (uint32_t)clockUTCMinutes({2026, 12, 31, 23, 45}) * 60;
    formatCycleTime(TimeView::Finish, Phase::Running, 3600000, 0, true, now, label, value);
    assert(!strcmp(label, "F+1:") && !strcmp(value, "0:45"));
    formatCycleTime(TimeView::Finish, Phase::Running, 99 * 3600000u, 0, true, now, label, value);
    assert(!strcmp(label, "F+5:") && !strcmp(value, "2:45"));
    puts("PASS RTC finish estimate in local time, midnight/year rollover and multi-day duration");

    for (Phase phase : {Phase::Idle, Phase::Preheat, Phase::Done, Phase::SensorFault, Phase::SystemFault})
    {
        formatCycleTime(TimeView::Finish, phase, duration, 0, true, now, label, value);
        assert(!strcmp(label, "Fin:") && !strcmp(value, "--:--"));
    }
    formatCycleTime(TimeView::Finish, Phase::Running, duration, 0, false, now, label, value);
    assert(!strcmp(value, "--:--"));
    formatCycleTime(TimeView::Finish, Phase::Running, duration, 0, true, CLOCK_MAX_STAMP - 1, label, value);
    assert(!strcmp(value, "--:--"));
    puts("PASS finish time unavailable before running, on fault or without valid RTC; no epoch wrap");

    ViewStorage storage;
    assert(readTimeView(storage) == TimeView::Elapsed && storage.writes == 0);
    for (int mode = 0; mode < 3; ++mode)
    {
        assert(writeTimeView(storage, mode));
        assert((int)readTimeView(storage) == mode);
    }
    unsigned writes = storage.writes;
    assert(!writeTimeView(storage, -1) && !writeTimeView(storage, 3) && storage.writes == writes);
    storage.value = 255;
    assert(readTimeView(storage) == TimeView::Elapsed);
    storage.failWrite = true;
    assert(!writeTimeView(storage, 1));
    storage.failWrite = false;
    storage.badRead = true;
    assert(!writeTimeView(storage, 2));
    puts("PASS display preference persists, defaults compatibly and detects bad values/write/readback failures");
}
