#include "../TelegramPolicy.h"
#include <cassert>
#include <cstdio>
int main()
{
    assert(telegramAuthorized(5000000000LL, 5000000000LL, 5000000000LL));
    assert(!telegramAuthorized(12, 12, 13));
    assert(!telegramAuthorized(12, -12, 12));
    assert(!telegramAuthorized(0, 0, 0));
    puts("PASS Telegram private chat authorization, 64-bit IDs");
    const int64_t now = 1800000000LL;
    assert(telegramFresh(now, now));
    assert(telegramFresh(now, now - 90));
    assert(telegramFresh(now, now + 10));
    assert(!telegramFresh(now, now - 91));
    assert(!telegramFresh(now, now + 11));
    assert(!telegramFresh(now, now - 10800));
    assert(!telegramFresh(now, 0));
    puts("PASS Telegram freshness policy and UTC offset rejection");

    assert(telegramBeaconCommand("/b0") == 0 && telegramBeaconCommand("/b1") == 1);
    assert(telegramBeaconCommand("/b2") == 2 && telegramBeaconCommand("/b3") == 3);
    assert(telegramBeaconCommand("/b99") == 99);
    const char* invalidCommands[] = {nullptr, "", "/", "/b", "/beacon", "/b01",
                                     "/b-1", "/b100", "/b3 ahora"};
    for (const char* invalid : invalidCommands)
        assert(telegramBeaconCommand(invalid) == -1);
    puts("PASS Telegram beacon commands accept only /b0 through /b99");

    assert(telegramDebugToggle("/debug"));
    const char* notDebug[] = {nullptr, "", "/DEBUG", "/debug on", "/debugx", "Debug"};
    for (const char* text : notDebug)
        assert(!telegramDebugToggle(text));
    puts("PASS Telegram debug toggle accepts only the exact /debug");

    assert(telegramTempStep("Temp +1") == 1 && telegramTempStep("Temp -1") == -1);
    assert(telegramTempStep("Temp +5") == 5 && telegramTempStep("Temp -5") == -5);
    const char* notSteps[] = {nullptr, "", "Temp", "Temp +", "Temp +2", "Temp +10",
                              "Temp +5 ahora", "Temp+5", "temp +5", "Horas +1", "/temp 65"};
    for (const char* text : notSteps)
        assert(telegramTempStep(text) == 0);
    puts("PASS Telegram temperature buttons accept only Temp +/-1 and Temp +/-5");

    constexpr uint32_t hour = 3600000;
    StatusBeacon beacon;
    beacon.observe(3, 0);
    assert(!beacon.due(hour));
    beacon.configure(2, 100);
    beacon.observe(3, hour);
    assert(!beacon.due(2 * hour + 99) && beacon.due(2 * hour + 100));
    beacon.attempted(2 * hour + 100);
    assert(!beacon.due(2 * hour + 101));
    beacon.observe(2, 3 * hour);
    assert(!beacon.due(8 * hour));
    beacon.observe(3, 8 * hour);
    assert(beacon.due(8 * hour));  // El mismo ciclo estuvo suspendido.
    beacon.observe(5, 10 * hour);  // La red no llego a observar la parada intermedia.
    assert(!beacon.due(10 * hour) && beacon.due(12 * hour));
    beacon.configure(0, 12 * hour);
    assert(!beacon.due(20 * hour));
    beacon.configure(255, 20 * hour);  // Preferencia guardada fuera de rango.
    assert(beacon.interval() == 0);
    beacon.configure(1, 0xfffffff0u);
    assert(!beacon.due(hour - 17) && beacon.due(hour - 16));
    puts("PASS Telegram beacon tracks active cycles, reconfiguration, skipped stops and millis rollover");
}
