#include "../Display.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

uint32_t fakeMillis = 0;
bool networkAP()
{
    return false;
}
bool networkConnected()
{
    return false;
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
    return false;
}
unsigned networkOTAProgress()
{
    return 0;
}

struct UI
{
    Display display;
    Oven oven;
    ProgramLibrary lib;
    std::vector<LocalCommand> commands;
    UI()
    {
        display.begin();
        draw();
    }
    Snapshot snapshot()
    {
        Snapshot s{oven.temp, oven.hours, 25, oven.elapsedMs, oven.phase, false, true, false, 0};
        s.program = oven.program;
        if (s.program.combined())
            memcpy(s.programName, lib.programs[s.program.selected].name, sizeof(s.programName));
        return s;
    }
    void draw()
    {
        fakeMillis += 60;
        display.render(snapshot(), &lib);
    }
    void turn(int d)
    {
        display.rotate(d, snapshot(), &lib);
        draw();
    }
    void tap()
    {
        display.press(snapshot(), &lib);
        LocalCommand command;
        if (display.read(command))
        {
            commands.push_back(command);
            bool ok = true;
            oven.sample(25, fakeMillis);
            switch (command.action)
            {
                case Action::SaveSlot:
                    assert(command.revision == lib.revision && validSlot(command.slot, false));
                    lib.slots[command.value] = command.slot;
                    ++lib.revision;
                    break;
                case Action::SaveProgram:
                    assert(command.revision == lib.revision &&
                           validDefinition(command.program, lib));
                    lib.programs[command.value] = command.program;
                    ++lib.revision;
                    break;
                case Action::SelectProgram:
                    ok = oven.selectProgram(lib, command.value, fakeMillis);
                    break;
                case Action::DeleteProgram:
                    assert(command.revision == lib.revision);
                    lib.programs[command.value] = ProgramDefinition{};
                    ++lib.revision;
                    break;
                case Action::SelectManual:
                    ok = oven.selectManual(fakeMillis);
                    break;
                case Action::Start:
                    ok = oven.start(fakeMillis);
                    break;
                case Action::Stop:
                    ok = oven.stop(fakeMillis);
                    break;
                default:
                    assert(false);
            }
            assert(ok);
            display.result(ok, RejectReason::None);
        }
        draw();
    }
    void slot(int temp, int hours)
    {
        const auto before = commands.size();
        tap();
        tap();
        turn(temp - 60);
        tap();
        turn(1);
        tap();
        turn(hours - 8);
        tap();
        assert(commands.size() == before);
        turn(1);
        tap();
        assert(commands.size() == before + 1 && commands.back().action == Action::SaveSlot);
        assert(commands.back().slot.temp == (unsigned)temp &&
               commands.back().slot.hours == (unsigned)hours);
    }
};

int main()
{
    UI ui;
    ui.turn(-1);
    ui.tap();
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "Subprogramas", 12));
    ui.tap();
    ui.slot(80, 2);
    ui.turn(1);
    ui.slot(50, 3);
    ui.turn(1);
    ui.slot(60, 4);
    ui.turn(8);
    ui.tap();
    ui.turn(1);
    ui.tap();
    ui.tap();
    ui.tap();
    for (int letter : {0, 1, 0, 2})
    {
        ui.tap();
        ui.turn(letter);
        ui.tap();
    }
    assert(ui.lib.programs[0].count == 0);
    ui.turn(1);
    ui.tap();
    assert(ui.commands.back().action == Action::SaveProgram);
    assert(ui.lib.programs[0].count == 4);
    const uint32_t ids[] = {0, 1, 0, 2};
    assert(!memcmp(ui.lib.programs[0].slots, ids, sizeof(ids)));
    // Insertar y quitar en el borrador no modifica el programa ya guardado.
    ui.turn(1);
    ui.tap();
    ui.tap();
    ui.turn(1);
    ui.tap();
    ui.turn(1);
    ui.tap();
    ui.tap();
    ui.turn(2);
    ui.tap();
    assert(ui.lib.programs[0].count == 4);
    ui.turn(5);
    ui.tap();
    ui.tap();
    ui.tap();
    assert(ui.oven.program.combined() && ui.oven.phase == Phase::Idle);
    assert(!memcmp(LiquidCrystal_I2C::cells[2] + 8, "[CFG][P01]", 10));
    ui.tap();
    assert(ui.oven.phase == Phase::Preheat);
    puts("PASS native encoder: create A/B/C, save A-B-A-C, insert/remove draft, select and start");

    const auto before = ui.commands.size();
    ui.turn(2);
    ui.tap();
    ui.turn(1);
    ui.tap();
    ui.turn(10);
    ui.tap();
    const auto opened = fakeMillis - 60;
    fakeMillis = opened + 5000;
    ui.display.render(ui.snapshot(), &ui.lib);
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "P01", 3));
    fakeMillis = opened + 19999;
    ui.display.render(ui.snapshot(), &ui.lib);
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "P01", 3));
    fakeMillis = opened + 20000;
    ui.display.render(ui.snapshot(), &ui.lib);
    fakeMillis += 50;
    ui.display.render(ui.snapshot(), &ui.lib);
    assert(LiquidCrystal_I2C::cells[2][13] == '>');
    assert(ui.commands.size() == before && ui.oven.phase == Phase::Preheat);
    puts("PASS MAN execution timeout is 20 s, preserves P01 focus and never stops the cycle");

    ui.tap();
    ui.turn(2);
    ui.tap();
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "Los subprogramas ", 16));
    assert(LiquidCrystal_I2C::cells[3][0] != ' ');
    char previous[20];
    memcpy(previous, LiquidCrystal_I2C::cells[1], 20);
    ui.turn(1);
    assert(!memcmp(previous, LiquidCrystal_I2C::cells[0], 20));
    ui.tap();
    ui.turn(1);
    ui.tap();
    ui.turn(-1);
    ui.tap();
    ui.turn(3);
    ui.tap();
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "RELOJ RTC:", 10));
    const auto cfgOpened = fakeMillis - 60;
    fakeMillis = cfgOpened + 5000;
    ui.display.render(ui.snapshot(), &ui.lib);
    fakeMillis += 50;
    ui.display.render(ui.snapshot(), &ui.lib);
    assert(LiquidCrystal_I2C::cells[2][8] == '>');
    assert(ui.commands.size() == before && ui.oven.phase == Phase::Preheat);
    puts("PASS four-row help scroll and press return; CFG help keeps 5 s and CFG focus");

    ui.tap();
    ui.turn(-1);
    ui.tap();
    assert(LiquidCrystal_I2C::cells[2][8] == '>');
    ui.turn(1);
    ui.tap();
    ui.tap();
    ui.tap();
    ui.tap();
    ui.turn(-1);
    ui.tap();
    ui.turn(2);
    ui.display.press(ui.snapshot(), &ui.lib);
    LocalCommand rejected;
    assert(ui.display.read(rejected) && rejected.action == Action::SaveSlot);
    ui.display.result(false, RejectReason::Changed);
    ui.draw();
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "OPERACION RECHAZADA", 18));
    assert(ui.lib.slots[0].temp == 80);
    puts("PASS rejected local save displays reason and cannot announce a saved draft");
    Display times;
    auto state = ui.snapshot();
    state.phase = Phase::Running;
    state.timeView = TimeView::Finish;
    state.rtcOK = true;
    state.rtcStamp = (uint32_t)clockUTCMinutes({2026, 11, 30, 9, 5}) * 60;
    state.elapsedMs = 3600000;
    state.program.index = 0;
    state.hours = 2;
    fakeMillis += 250;
    times.render(state, &ui.lib);
    assert(!memcmp(LiquidCrystal_I2C::cells[1] + 10, "Fin:--:--", 9));
    state.program.index = 3;
    state.hours = 4;
    state.temp = 60;
    fakeMillis += 250;
    times.render(state, &ui.lib);
    assert(!memcmp(LiquidCrystal_I2C::cells[1] + 10, "Fin:12:05", 9));
    puts("PASS native finish estimate appears only while counting the final combined step");
    UI named;
    named.lib.slots[0] = {80, 99};
    named.lib.programs[0].count = PROGRAM_STEPS;
    memcpy(named.lib.programs[0].name, "ABCDEFGH", 9);
    named.turn(-1);
    named.tap();
    named.turn(1);
    named.tap();
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "P01 ABCDEFGH 20 p.", 18));
    named.tap();
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "P01 ABCDEFGH 20 p.", 18));
    named.tap();
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "Aplicar P01", 11));
    named.tap();
    named.tap();
    named.turn(2);
    named.tap();
    named.turn(1);
    named.tap();
    named.turn(PROGRAM_COUNT);
    named.tap();
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "P01 ABCDEFGH 01/20", 18));
    puts("PASS eight-character program name fits list, entry, review and active execution screens");
    UI deletion;
    deletion.lib.revision = 7;
    deletion.lib.slots[0] = {60, 1};
    deletion.lib.programs[1].count = 1;
    deletion.turn(-1);
    deletion.tap();
    deletion.turn(1);
    deletion.tap();
    deletion.turn(1);
    deletion.tap();
    deletion.turn(3);
    deletion.tap();
    deletion.turn(1);
    deletion.tap();
    assert(deletion.commands.back().action == Action::DeleteProgram);
    assert(deletion.lib.programs[1].count == 0);
    puts("PASS native delete captures current library revision without requiring a prior edit");
}
