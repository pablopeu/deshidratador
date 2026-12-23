#include "../FaultDiagnostics.h"
#include "../Outputs.h"
#include "../RunStorage.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

int main()
{
    Oven oven;
    oven.begin(0);
    oven.temp = 46;
    oven.hours = 10;
    oven.elapsedMs = 60000;
    oven.fail(Phase::SystemFault, 1);
    for (uint32_t now : {1000u, 2000u, 3000u})
        oven.sample(25, now);

    bool reserved = false, saved = false, permit = true, writeOK = true;
    RunRecord stored{};
    const auto reserve = [&]() { reserved = true; return permit; };
    const auto save = [&](const Oven& candidate)
    {
        assert(oven.phase == Phase::SystemFault);
        const auto out = requestedOutputs(candidate, 3000, true, true, false);
        assert(!out.heater && !out.fan);
        stored = runRecord(candidate, 0);
        saved = true;
        return writeOK;
    };

    assert(acknowledgeSystem(oven, 3000, false, true, true, false, false, reserve, save) == SystemReset::Storage);
    assert(acknowledgeSystem(oven, 3000, true, false, true, false, false, reserve, save) == SystemReset::Watchdog);
    assert(acknowledgeSystem(oven, 3000, true, true, false, false, false, reserve, save) == SystemReset::Encoder);
    assert(acknowledgeSystem(oven, 8000, true, true, true, false, false, reserve, save) == SystemReset::Sensor);
    assert(!reserved && !saved);
    permit = false;
    assert(acknowledgeSystem(oven, 3000, true, true, true, false, false, reserve, save) == SystemReset::Busy);
    assert(reserved && !saved);
    permit = true;
    assert(acknowledgeSystem(oven, 3000, true, true, true, false, false, reserve, save) == SystemReset::Cleared);
    assert(saved && oven.phase == Phase::Idle && !oven.relay);
    assert(stored.cycle.phase == (uint32_t)Phase::Idle && stored.cycle.elapsedMs == 60000);
    assert(stored.cycle.temp == 46 && stored.cycle.hours == 10);

    oven.fail(Phase::SystemFault, 3100);
    writeOK = false;
    assert(acknowledgeSystem(oven, 3200, true, true, true, false, false, reserve, save) == SystemReset::Storage);
    assert(oven.phase == Phase::StorageFault && !oven.relay);
    char text[160]{};
    describeFault(text, sizeof(text), Phase::SystemFault, FaultCause::Restored, 3, true, true, 25);
    assert(strstr(text, "causa original no registrada") && strstr(text, "arranque: 3"));
    describeFault(text, sizeof(text), Phase::SystemFault, FaultCause::WatchdogReset, 6, true, true, 25);
    assert(strstr(text, "watchdog con ciclo activo") && strstr(text, "arranque: 6"));
    puts("PASS local system recovery verifies health, OTA exclusion, durable Idle and safe outputs");
}
