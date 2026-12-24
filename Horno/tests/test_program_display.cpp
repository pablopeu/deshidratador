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
    void seek(const char* label)
    {
        if (*label == '[')
            ++label;
        for (int i = 0; i < 64; ++i)
        {
            for (const auto& row : LiquidCrystal_I2C::cells)
                for (int col = 0; col < 20; ++col)
                    if (row[col] == '>')
                    {
                        const int start = col + 1 + (col < 18 && row[col + 1] == '[' ? 1 : 0);
                        if (strlen(label) <= (size_t)(20 - start) &&
                            !memcmp(row + start, label, strlen(label)))
                            return;
                    }
            turn(1);
        }
        fprintf(stderr, "No se encontro el foco %s\n", label);
        assert(false);
    }
    void choose(const char* label)
    {
        seek(label);
        tap();
    }
};

int main()
{
    UI ui;
    ui.choose("[PRG]");
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "SIN PROGRAMAS", 13));
    assert(ui.commands.empty());
    ui.choose("[Biblioteca]");
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "Subprogramas", 12));
    ui.choose("Subprogramas");
    ui.slot(80, 2);
    ui.turn(1);
    ui.slot(50, 3);
    ui.turn(1);
    ui.slot(60, 4);
    ui.choose("[Volver]");
    ui.choose("Programas");
    ui.choose("P01");
    ui.choose("Crear");
    for (int letter : {0, 1, 0, 2})
    {
        ui.choose("Agregar paso");
        ui.turn(letter);
        ui.tap();
    }
    assert(ui.lib.programs[0].count == 0);
    ui.choose("[Guardar]");
    assert(ui.commands.back().action == Action::SaveProgram);
    assert(ui.lib.programs[0].count == 4);
    const uint32_t ids[] = {0, 1, 0, 2};
    assert(!memcmp(ui.lib.programs[0].slots, ids, sizeof(ids)));
    // Insertar y quitar en el borrador no modifica el programa ya guardado.
    ui.choose("Editar pasos");
    ui.choose("01 A");
    ui.choose("Insertar antes");
    ui.choose("B ");
    ui.choose("01 B");
    ui.choose("Quitar paso");
    assert(ui.lib.programs[0].count == 4);
    ui.choose("[Volver]");
    ui.choose("[Volver]");
    ui.choose("[Volver]");
    ui.choose("[Volver]");
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "ELEGIR PROGRAMA", 14));
    ui.choose("P01");
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "P01 04 pasos", 12));
    assert(!memcmp(LiquidCrystal_I2C::cells[2] + 1, "Total: 11h", 10));
    ui.choose("Elegir P01");
    assert(ui.oven.program.combined() && ui.oven.phase == Phase::Idle);
    assert(!memcmp(LiquidCrystal_I2C::cells[2] + 8, "[CFG][PRG]", 10));
    assert(!memcmp(LiquidCrystal_I2C::cells[3], "P01 PARADO", 10));
    ui.choose("[INICIO]");
    assert(ui.oven.phase == Phase::Preheat);
    assert(!memcmp(LiquidCrystal_I2C::cells[2] + 13, "[P01]", 5));
    puts("PASS native encoder: create A/B/C, save A-B-A-C, insert/remove draft, choose from PRG and start");

    const auto before = ui.commands.size();
    ui.choose("[P01]");
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "CICLO EN MARCHA", 14));
    ui.choose("Ejecucion");
    const auto opened = fakeMillis - 60;
    fakeMillis = opened + 19999;
    ui.display.render(ui.snapshot(), &ui.lib);
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "P01", 3));
    fakeMillis = opened + 20000;
    ui.display.render(ui.snapshot(), &ui.lib);
    fakeMillis += 50;
    ui.display.render(ui.snapshot(), &ui.lib);
    assert(LiquidCrystal_I2C::cells[2][13] == '>');
    assert(ui.commands.size() == before && ui.oven.phase == Phase::Preheat);
    puts("PASS PRG execution timeout is 20 s, preserves P01 focus and never stops the cycle");

    ui.choose("[P01]");
    ui.choose("[Biblioteca]");
    ui.choose("[Ayuda Programas]");
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "Los subprogramas ", 16));
    char previous[20];
    memcpy(previous, LiquidCrystal_I2C::cells[1], 20);
    ui.turn(1);
    assert(!memcmp(previous, LiquidCrystal_I2C::cells[0], 20));
    ui.tap();
    ui.choose("[Volver]");
    ui.choose("[Volver]");
    ui.choose("[CFG]");
    ui.choose("Ayuda");
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "RELOJ RTC:", 10));
    ui.tap();
    assert(LiquidCrystal_I2C::cells[2][14] == '>');
    assert(!memcmp(LiquidCrystal_I2C::cells[2] + 1, "PID-Autotune", 12));
    ui.tap();  // Volver a la misma ayuda, no abrir el regulador.
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "RELOJ RTC:", 10));
    fakeMillis += 5000;
    ui.display.render(ui.snapshot(), &ui.lib);
    fakeMillis += 50;
    ui.display.render(ui.snapshot(), &ui.lib);
    assert(LiquidCrystal_I2C::cells[2][8] == '>');
    assert(ui.commands.size() == before && ui.oven.phase == Phase::Preheat);
    puts("PASS four-row help scroll and press return; CFG help keeps 5 s and CFG focus");

    ui.choose("[P01]");
    ui.choose("[Biblioteca]");
    ui.choose("Subprogramas");
    ui.choose("A ");
    ui.seek("[Guardar]");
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
    assert(!memcmp(LiquidCrystal_I2C::cells[1], "Fin  --:--", 10));
    state.program.index = 3;
    state.hours = 4;
    state.temp = 60;
    fakeMillis += 250;
    times.render(state, &ui.lib);
    assert(!memcmp(LiquidCrystal_I2C::cells[1], "Fin  12:05", 10));
    puts("PASS native finish estimate appears only while counting the final combined step");

    UI named;
    named.lib.slots[0] = {80, 99};
    named.lib.programs[0].count = PROGRAM_STEPS;
    memcpy(named.lib.programs[0].name, "ABCDEFGH", 9);
    named.choose("[PRG]");
    assert(!memcmp(LiquidCrystal_I2C::cells[1] + 1, "P01 ABCDEFGH 1980h", 18));
    named.choose("P01");
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "P01 ABCDEFGH 20 p.", 18));
    assert(!memcmp(LiquidCrystal_I2C::cells[1] + 1, "Elegir P01", 10));
    named.tap();
    named.tap();
    named.choose("[P01]");
    named.choose("Ejecucion");
    assert(!memcmp(LiquidCrystal_I2C::cells[0] + 1, "P01 ABCDEFGH 01/20", 18));
    puts("PASS eight-character name, 1980-hour total, review and active execution fit LCD");

    Display extremes;
    auto edge = named.snapshot();
    edge.actual = -55;
    edge.program.index = 19;
    fakeMillis += 250;
    extremes.render(edge, &named.lib);
    assert(!memcmp(LiquidCrystal_I2C::cells[0], "Real -55C A20/20 80C", 20));
    edge.phase = Phase::SensorFault;
    fakeMillis += 250;
    extremes.render(edge, &named.lib);
    assert(!memcmp(LiquidCrystal_I2C::cells[3], "RESET SENSOR", 12));
    assert(!memcmp(LiquidCrystal_I2C::cells[2] + 13, "[PRG]", 5));
    puts("PASS last of twenty steps, negative sensor value and full recovered fault label remain visible");

    UI deletion;
    deletion.lib.revision = 7;
    deletion.lib.slots[0] = {60, 1};
    deletion.lib.programs[1].count = 1;
    deletion.choose("[PRG]");
    deletion.choose("[Biblioteca]");
    deletion.choose("Programas");
    deletion.choose("P02");
    deletion.choose("Borrar");
    deletion.choose("[Si]");
    assert(deletion.commands.back().action == Action::DeleteProgram);
    assert(deletion.lib.programs[1].count == 0);
    puts("PASS native delete captures current library revision without requiring a prior edit");

    UI quick;
    quick.lib.revision = 12;
    quick.lib.slots[0] = {60, 1};
    quick.lib.programs[2].count = 1;
    quick.lib.programs[9].count = 1;
    quick.choose("[PRG]");
    assert(!memcmp(LiquidCrystal_I2C::cells[1] + 1, "P03", 3));
    assert(!memcmp(LiquidCrystal_I2C::cells[2] + 1, "P10", 3));
    quick.choose("P10");
    assert(quick.commands.empty() && !quick.oven.program.combined());
    quick.choose("[Volver]");
    assert(quick.commands.empty());
    quick.choose("P10");
    quick.choose("Elegir P10");
    assert(quick.commands.size() == 1 && quick.commands.back().revision == 12);
    assert(quick.oven.program.selected == 9 && quick.oven.phase == Phase::Idle);
    quick.choose("[PRG]");
    assert(LiquidCrystal_I2C::cells[2][0] == '>');
    quick.choose("Volver a manual");
    assert(!quick.oven.program.combined() && quick.oven.phase == Phase::Idle);
    puts("PASS sparse picker contains only saved programs; review/cancel do not write, choice stays idle, selected focus and manual return work");

    quick.choose("[PRG]");
    quick.choose("P03");
    const auto unchanged = quick.commands.size();
    fakeMillis += 20000;
    quick.display.render(quick.snapshot(), &quick.lib);
    assert(quick.commands.size() == unchanged && !quick.oven.program.combined());
    assert(LiquidCrystal_I2C::cells[2][13] == '>');
    quick.tap();
    quick.choose("P03");
    ++quick.lib.revision;
    quick.display.press(quick.snapshot(), &quick.lib);
    LocalCommand stale;
    assert(quick.display.read(stale) && stale.action == Action::SelectProgram);
    assert(stale.revision == 12 && stale.revision != quick.lib.revision);
    quick.display.result(false, RejectReason::Changed);
    quick.draw();
    assert(!memcmp(LiquidCrystal_I2C::cells[1], "Revisar programa", 16));
    assert(!quick.oven.program.combined());
    puts("PASS review timeout discards choice; concurrent library change retains reviewed revision and shows rejection");
}
