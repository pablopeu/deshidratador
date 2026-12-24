#include "../SensorTelemetry.h"
#include <cassert>
#include <cstdio>

struct Bus
{
    bool first = true, second = true;
    unsigned resets = 0, reads = 0;
    uint8_t command = 0;

    bool reset() { return ++resets == 1 ? first : second; }
    void select(const uint8_t* rom) { assert(rom[0] == 0x28); }
    void write(uint8_t value, bool = false) { command = value; }
    uint8_t read() { return reads++ == 0 ? 0x50 : 0; }
    uint8_t crc8(const uint8_t*, int) { return 0; }
};

int main()
{
    const uint8_t rom[8]{0x28};
    Bus missingStart{false};
    assert(!requestSensorConversion(missingStart, rom, false) && missingStart.command == 0);
    Bus start;
    assert(requestSensorConversion(start, rom, false) && start.command == 0x44);
    Bus missingBefore{false};
    assert(readDs18b20(missingBefore, rom).issue == SensorIssue::BeforeReadPresence);
    assert(missingBefore.reads == 0);
    Bus missingAfter{true, false};
    assert(readDs18b20(missingAfter, rom).issue == SensorIssue::AfterReadPresence);
    assert(missingAfter.reads == 9);
    Bus valid;
    assert(readDs18b20(valid, rom).temperature == 5.0f && valid.command == 0xbe);
    puts("PASS presence is checked independently at conversion, before reading and after reading");

    SensorTelemetry stats;
    stats.edge(SensorEdge::HeaterOn, 1000);
    stats.edge(SensorEdge::FanOn, 1100);
    stats.attempt(1200, {55});
    const auto firstBeacon = stats.snapshot().counts;
    stats.attempt(1251, {NAN, SensorIssue::ConversionPresence});
    stats.observePause(true, 1251, 1800000000, SensorIssue::ConversionPresence);
    stats.edge(SensorEdge::HeaterOff, 1252);
    stats.attempt(1400, {NAN, SensorIssue::BeforeReadPresence});
    stats.observePause(true, 1400, 0, SensorIssue::BeforeReadPresence);
    stats.attempt(1800, {50, SensorIssue::None, true});
    stats.observePause(false, 4251, 0, SensorIssue::Unknown);
    stats.attempt(5000, {NAN, SensorIssue::AfterReadPresence});
    stats.observePause(true, 5000, 1800000004, SensorIssue::AfterReadPresence);
    stats.observePause(false, 8500, 0, SensorIssue::Unknown);
    const auto report = stats.snapshot();
    const auto delta = report.counts.since(firstBeacon);
    assert(delta.total.failed == 3 && delta.total.valid == 1 && delta.total.retried == 1);
    assert(delta.presence[0] == 1 && delta.presence[1] == 1 && delta.presence[2] == 1);
    assert(delta.near[0].failed == 0 && delta.near[1].failed == 1);
    assert(delta.near[2].failed == 1 && delta.quiet.failed == 1 && delta.quiet.retried == 1);
    assert(delta.pauses == 2 && delta.pauseMs == 6500);
    assert(report.recent[0].durationMs == 3500 && report.recent[0].stamp == 1800000004);
    assert(report.recent[1].issue == SensorIssue::ConversionPresence &&
           report.recent[1].durationMs == 3000 && report.recent[1].edgeAge[0] == 251 &&
           report.recent[1].edgeAge[1] == NO_EDGE_AGE);
    puts("PASS sensor interval retains comparison counts, first cause and two pause records");

    stats.startCycle();
    assert(stats.snapshot().counts.total.valid == 0 && stats.snapshot().counts.pauses == 0);
    stats.edge(SensorEdge::FanOff, 0xffff0000u);
    stats.observePause(true, 0xffffff80u, 0, SensorIssue::AfterReadPresence);
    stats.observePause(false, 0x180u, 0, SensorIssue::Unknown);
    assert(stats.snapshot().counts.pauseMs == 512 && stats.snapshot().recent[0].stamp == 0);
    puts("PASS sensor pause survives millis rollover and new cycle resets report");
}
