#include "../Display.h"
#include "../LargeTemperature.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

uint32_t fakeMillis = 0;
bool ap = false, connected = true, ota = false;
bool networkAP()
{
    return ap;
}
bool networkConnected()
{
    return connected;
}
uint32_t networkStationIP()
{
    return 0;
}
bool networkBotReady()
{
    return false;
}
bool networkOTAUpdating()
{
    return ota;
}
unsigned networkOTAProgress()
{
    return 42;
}

bool large()
{
    for (int row = 0; row < 2; ++row)
        for (char c : LiquidCrystal_I2C::cells[row])
            if (c >= 2 && c <= 6)
                return true;
    return false;
}
void draw(Display& display, const Snapshot& s, uint32_t now)
{
    fakeMillis = now;
    display.render(s);
}
void noCommand(Display& display)
{
    LocalCommand command;
    assert(!display.read(command));
}

int main()
{
    Snapshot s{60, 8, 59.4f, 4680000, Phase::Running, false, true, true, 0};
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 12, 2, 14, 32}) * 60;
    s.timeView = TimeView::Remaining;
    Display view;
    view.begin();
    draw(view, s, 1000);
    draw(view, s, 30999);
    assert(!large());
    draw(view, s, 31000);
    draw(view, s, 31050);
    assert(large());
    assert(!memcmp(LiquidCrystal_I2C::cells[2], "MAN Obj60C 08h", 13));
    assert(LiquidCrystal_I2C::cells[2][19] == 1);
    assert(!memcmp(LiquidCrystal_I2C::cells[3], "Res 06:42 MANT 14:32", 20));
    assert(!LiquidCrystal_I2C::visible && !LiquidCrystal_I2C::blinking);
    const int writes = LiquidCrystal_I2C::writes;
    draw(view, s, 31300);
    assert(LiquidCrystal_I2C::writes == writes);
    uint8_t wifi[8];
    memcpy(wifi, LiquidCrystal_I2C::glyphs[1], sizeof(wifi));
    s.actual = 61.7f;
    draw(view, s, 31500);
    assert(large() && LiquidCrystal_I2C::writes > writes);
    assert(!memcmp(wifi, LiquidCrystal_I2C::glyphs[1], sizeof(wifi)));
    assert(LiquidCrystal_I2C::createCalls[0] == 0);
    for (int i = 1; i < 7; ++i)
        assert(LiquidCrystal_I2C::createCalls[i] == 1);
    assert(LiquidCrystal_I2C::createCalls[7] == 0);
    noCommand(view);
    puts("PASS reading view starts at 30 seconds, updates real temperature differentially and preserves WiFi/counter");

    view.press(s);
    draw(view, s, 31600);
    assert(!large() && !LiquidCrystal_I2C::blinking);
    noCommand(view);
    view.press(s);
    draw(view, s, 31700);
    assert(LiquidCrystal_I2C::blinking && LiquidCrystal_I2C::col == 16);
    noCommand(view);
    view.press(s);
    LocalCommand command;
    assert(view.read(command) && command.action == Action::Temp && command.value == 60);
    draw(view, s, 61700);
    draw(view, s, 61750);
    assert(large());
    view.rotate(3, s);
    draw(view, s, 61850);
    assert(!large() && LiquidCrystal_I2C::cells[0][15] == '>');
    noCommand(view);
    puts("PASS first press or complete rotation event only wakes main with its focus; second event edits normally");

    Display timing;
    draw(timing, s, 0xffffe000u);
    fakeMillis = 0xffffe100u;
    timing.rotate(2, s);
    draw(timing, s, 0xffffe100u);
    draw(timing, s, uint32_t(0xffffe100u + 29999u));
    assert(!large());
    draw(timing, s, uint32_t(0xffffe100u + 30050u));
    assert(large());
    timing.press(s);
    draw(timing, s, uint32_t(0xffffe100u + 30150u));
    noCommand(timing);
    assert(!large() && !memcmp(LiquidCrystal_I2C::cells[2] + 1, "PARAR ]", 7));
    timing.press(s);
    draw(timing, s, uint32_t(0xffffe100u + 30250u));
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "DETENER EL HORNO?", 16));
    puts("PASS inactivity handles millis rollover and waking over PARAR never opens confirmation on first press");

    for (Phase phase : {Phase::Idle, Phase::Done, Phase::SensorFault, Phase::Overheat,
                        Phase::StorageFault, Phase::SystemFault})
    {
        s.phase = Phase::Running;
        Display d;
        draw(d, s, 1000);
        draw(d, s, 31050);
        assert(large());
        s.phase = phase;
        draw(d, s, 31150);
        assert(!large());
        draw(d, s, 100000);
        assert(!large());
        noCommand(d);
    }
    puts("PASS stop, done and every fault automatically restore the normal screen");

    s.phase = Phase::Preheat;
    s.program.selected = 0;
    s.program.count = 20;
    s.program.index = 19;
    s.program.wait = 2;
    s.program.steps[19] = {0, 60, 8};
    Display combined;
    draw(combined, s, 500);
    draw(combined, s, 30550);
    assert(large());
    assert(!memcmp(LiquidCrystal_I2C::cells[2], "P01 A20/20 60C 08h", 18));
    assert(!memcmp(LiquidCrystal_I2C::cells[3] + 10, "BAJA", 4));
    s.timeView = TimeView::Finish;
    draw(combined, s, 30800);
    assert(!memcmp(LiquidCrystal_I2C::cells[3], "Fin --:--", 9));
    ap = true;
    draw(combined, s, 31000);
    assert(LiquidCrystal_I2C::cells[2][19] == 'A');
    ap = connected = false;
    draw(combined, s, 31200);
    assert(LiquidCrystal_I2C::cells[2][19] == '-');
    s.sensorOK = false;
    draw(combined, s, 31400);
    assert(!large());
    s.sensorOK = true;
    ota = true;
    draw(combined, s, 31600);
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "ACTUALIZANDO FW", 14));
    assert(!large());
    noCommand(combined);
    puts("PASS combined step twenty, passive cooling, unavailable finish, AP/disconnected and sensor/OTA priority");

    ota = false;
    s.program = ProgramRun{};
    s.phase = Phase::Idle;
    Display fresh;
    draw(fresh, s, 1000);
    draw(fresh, s, 100000);
    s.phase = Phase::Running;
    draw(fresh, s, 100100);
    assert(!large());
    fresh.rotate(3, s);
    fresh.press(s);
    draw(fresh, s, 100200);
    draw(fresh, s, 105250);
    assert(!large());
    assert(LiquidCrystal_I2C::cells[2][8] == '>');
    draw(fresh, s, 130250);
    assert(large());
    noCommand(fresh);
    puts("PASS a new cycle receives full 30 seconds; menu timeout preserves focus before entering reading view");

    Display visible;
    draw(visible, s, 1000);
    draw(visible, s, 31000);
    assert(large());
    s.phase = Phase::SensorFault;
    draw(visible, s, 31020);  // Aun no corresponde el siguiente refresco del LCD.
    assert(large());
    visible.press(s);
    draw(visible, s, 31060);
    assert(!large() && !memcmp(LiquidCrystal_I2C::cells[0], "Real", 4));
    noCommand(visible);
    puts("PASS an event before the next LCD refresh wakes the still-visible reading view without opening an action");
}
