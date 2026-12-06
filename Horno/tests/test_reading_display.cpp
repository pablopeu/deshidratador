#include "../Display.h"
#include "../LargeTemperature.h"
#include "../LargeFinish.h"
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
bool finished()
{
    for (unsigned col = 0; col < 20; ++col)
    {
        if (LiquidCrystal_I2C::cells[0][col] != ' ' || LiquidCrystal_I2C::cells[3][col] != ' ')
            return false;
        for (unsigned row = 1; row <= 2; ++row)
            if (LiquidCrystal_I2C::cells[row][col] !=
                (col >= 4 && col < 16 ? (char)largeFinish::LETTERS[row - 1][col - 4] : ' '))
                return false;
    }
    return true;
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
    assert(LiquidCrystal_I2C::createCalls[7] == 1);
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

    for (Phase phase : {Phase::Idle, Phase::SensorFault, Phase::Overheat,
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
    puts("PASS stop and every fault automatically restore the normal screen");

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

    s.program = {};
    s.phase = Phase::Running;
    s.sensorOK = true;
    s.actual = 59.4f;
    s.elapsedMs = 3600000;
    s.hours = 1;
    for (bool rotate : {false, true})
    {
        Display end;
        end.begin();
        draw(end, s, 1000);
        s.phase = Phase::Done;
        s.fan = s.cooling = true;
        draw(end, s, 2000);
        assert(finished() && !LiquidCrystal_I2C::visible && !LiquidCrystal_I2C::blinking);
        noCommand(end);
        const int before = LiquidCrystal_I2C::writes;
        draw(end, s, 100000);
        assert(finished() && LiquidCrystal_I2C::writes == before);
        if (rotate)
            end.rotate(3, s);
        else
            end.press(s);
        draw(end, s, 100100);
        assert(!finished() && !LiquidCrystal_I2C::blinking);
        assert(s.phase == Phase::Done && s.elapsedMs == 3600000 && s.fan && s.cooling);
        noCommand(end);
        draw(end, s, 500000);
        assert(!finished());
        end.press(s);
        draw(end, s, 500100);
        assert(LiquidCrystal_I2C::blinking);  // Solo el segundo gesto permite editar.
        s.phase = Phase::Running;
        s.cooling = false;
    }
    puts("PASS FIN centered for full completion; first press/turn only dismisses once and preserves cycle/cooldown");

    Display once;
    draw(once, s, 1000);
    s.phase = Phase::Done;
    draw(once, s, 2000);
    once.press(s);
    draw(once, s, 2100);
    s.phase = Phase::Running;
    draw(once, s, 3000);
    s.phase = Phase::Done;
    draw(once, s, 4000);
    assert(finished());
    s.phase = Phase::Overheat;
    draw(once, s, 4100);
    assert(!finished() && !memcmp(LiquidCrystal_I2C::cells[3], "EXCESO TEMP", 11));
    s.phase = Phase::Done;
    draw(once, s, 4300);
    assert(!finished());
    Display restored;
    draw(restored, s, 5000);
    assert(!finished());
    puts("PASS a new completed cycle rearms FIN; fault and restored Done cannot repeat it");

    s.phase = Phase::Running;
    Display race;
    draw(race, s, 1000);
    draw(race, s, 31000);
    s.phase = Phase::Done;
    race.press(s);  // Fin entre render e input: no editar ni rearmar el cartel.
    race.press(s);
    draw(race, s, 31100);
    assert(!finished() && LiquidCrystal_I2C::blinking);
    noCommand(race);
    puts("PASS completion before LCD refresh consumes exactly one gesture");

    s.phase = Phase::Running;
    Display menu;
    draw(menu, s, 1000);
    menu.rotate(3, s);
    menu.press(s);
    draw(menu, s, 1200);
    s.phase = Phase::Done;
    draw(menu, s, 1400);
    assert(!finished() && !memcmp(LiquidCrystal_I2C::cells[0] + 1, "Reloj", 5));
    menu.rotate(1, s);  // Interactuar en el menu reconoce el fin pendiente.
    draw(menu, s, 1500);
    draw(menu, s, 7000);
    assert(!finished());
    noCommand(menu);
    puts("PASS FIN does not cover menus; input there prevents a later popup");

    for (bool invalid : {false, true})
    {
        Display priority;
        s.phase = Phase::Running;
        draw(priority, s, 1000);
        s.phase = Phase::Done;
        draw(priority, s, 2000);
        assert(finished());
        if (invalid)
            s.sensorOK = false;
        else
            ota = true;
        draw(priority, s, 2200);
        assert(!finished());
        if (!invalid)
            assert(!memcmp(LiquidCrystal_I2C::cells[0], "ACTUALIZANDO FW", 14));
        ota = false;
        s.sensorOK = true;
        draw(priority, s, 2400);
        assert(!finished());
        noCommand(priority);
    }
    puts("PASS OTA and invalid sensor override FIN without allowing it to return");
}
