#pragma once
#include "SensorDiagnostics.h"

enum class SensorRomState : uint8_t { Missing, First, Same, Changed, Saved, Unverified };
enum class SensorEdge : uint8_t { HeaterOn, HeaterOff, FanOn, FanOff, Count };

struct SensorAttempts
{
    uint32_t valid = 0, failed = 0, retried = 0;

    SensorAttempts since(const SensorAttempts& base) const
    {
        return {valid - base.valid, failed - base.failed, retried - base.retried};
    }

    void add(bool ok, bool recovered)
    {
        if (ok)
        {
            ++valid;
            if (recovered)
                ++retried;
        }
        else
            ++failed;
    }
};

constexpr unsigned SENSOR_EDGES = static_cast<unsigned>(SensorEdge::Count);
constexpr unsigned SENSOR_PRESENCE_STAGES = 3;
constexpr uint32_t NO_EDGE_AGE = UINT32_MAX;
constexpr uint32_t SENSOR_EDGE_WINDOW_MS = 250;

struct SensorCounters
{
    SensorAttempts total, near[SENSOR_EDGES]{}, quiet;
    uint32_t presence[SENSOR_PRESENCE_STAGES]{};
    uint32_t pauses = 0;
    uint64_t pauseMs = 0;

    SensorCounters since(const SensorCounters& base) const
    {
        SensorCounters delta;
        delta.total = total.since(base.total);
        delta.quiet = quiet.since(base.quiet);
        for (unsigned i = 0; i < SENSOR_EDGES; ++i)
            delta.near[i] = near[i].since(base.near[i]);
        for (unsigned i = 0; i < SENSOR_PRESENCE_STAGES; ++i)
            delta.presence[i] = presence[i] - base.presence[i];
        delta.pauses = pauses - base.pauses;
        delta.pauseMs = pauseMs - base.pauseMs;
        return delta;
    }
};

struct SensorEpisode
{
    uint64_t durationMs = 0;
    uint32_t stamp = 0;  // UTC, cero con reloj inválido.
    uint32_t edgeAge[SENSOR_EDGES]{};
    SensorIssue issue = SensorIssue::Unknown;
};

struct SensorReport
{
    SensorCounters counts;
    SensorEpisode recent[2]{};
};

class SensorTelemetry
{
    SensorReport report{};
    uint32_t edgeAt[SENSOR_EDGES]{}, lastPauseTick = 0;
    unsigned seenEdges = 0;
    bool paused = false;

    uint32_t age(unsigned i, uint32_t now) const
    {
        return seenEdges & (1u << i) ? now - edgeAt[i] : NO_EDGE_AGE;
    }

public:
    void edge(SensorEdge event, uint32_t now)
    {
        const unsigned i = static_cast<unsigned>(event);
        edgeAt[i] = now;
        seenEdges |= 1u << i;
    }

    void startCycle()
    {
        report.counts = SensorCounters{};
        for (auto& episode : report.recent)
            episode = SensorEpisode{};
        paused = false;
    }

    void attempt(uint32_t now, SensorReading reading)
    {
        const bool ok = reading.issue == SensorIssue::None && validSensorTemperature(reading.temperature);
        report.counts.total.add(ok, reading.crcRecovered);
        bool nearby = false;
        for (unsigned i = 0; i < SENSOR_EDGES; ++i)
        {
            if (age(i, now) <= SENSOR_EDGE_WINDOW_MS)
            {
                report.counts.near[i].add(ok, reading.crcRecovered);
                nearby = true;
            }
        }
        if (!nearby)
            report.counts.quiet.add(ok, reading.crcRecovered);

        const auto stage = static_cast<unsigned>(reading.issue) -
                           static_cast<unsigned>(SensorIssue::ConversionPresence);
        if (stage < SENSOR_PRESENCE_STAGES)
            ++report.counts.presence[stage];
    }

    bool isPaused() const { return paused; }

    // Observar antes de conmutar el SSR por la propia falla.
    void observePause(bool pending, uint32_t now, uint32_t utc, SensorIssue issue)
    {
        if (paused)
        {
            const uint32_t elapsed = now - lastPauseTick;
            report.counts.pauseMs += elapsed;
            report.recent[0].durationMs += elapsed;
        }
        if (pending && !paused)
        {
            report.recent[1] = report.recent[0];
            auto& episode = report.recent[0];
            episode = SensorEpisode{};
            episode.issue = issue;
            episode.stamp = utc;
            for (unsigned i = 0; i < SENSOR_EDGES; ++i)
                episode.edgeAge[i] = age(i, now);
            ++report.counts.pauses;
        }
        paused = pending;
        lastPauseTick = now;
    }

    const SensorReport& snapshot() const { return report; }
};
