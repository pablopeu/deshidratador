// Pantallas ilustrativas generadas con Display.cpp real; no accede a hardware ni NVS.
#include "Display.h"
#include "Version.h"
#include <cassert>
#include <cstdio>
#include <cstring>

uint32_t fakeMillis = 1000;
bool portal = false;
bool networkAP()
{
    return portal;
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

struct Screen
{
    Display display;
    Snapshot s{60, 8, 22.5f, 0, Phase::Idle, false, true, true, 0};
    ProgramLibrary library;

    Screen()
    {
        portal = false;
        s.rtcPresent = true;
        s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 12, 5, 14, 32}) * 60;
        library.revision = 1;
        library.slots[0] = {80, 2};
        library.slots[1] = {50, 3};
        library.slots[2] = {60, 4};
        library.programs[0].count = 4;
        const uint32_t slots[] = {0, 1, 0, 2};
        memcpy(library.programs[0].slots, slots, sizeof(slots));
        display.begin();
        draw();
    }
    void draw()
    {
        fakeMillis += 250;
        display.render(s, &library);
    }
    void turn(int delta)
    {
        display.rotate(delta, s, &library);
        draw();
    }
    void press()
    {
        display.press(s, &library);
        draw();
    }
    void choose(const char* label)
    {
        // Buscar el foco por su texto, como en las pruebas nativas de navegacion.
        for (unsigned i = 0; i < 64; ++i)
        {
            for (const auto& row : LiquidCrystal_I2C::cells)
                for (unsigned col = 0; col < 20; ++col)
                    if (row[col] == '>')
                    {
                        unsigned start = col + 1;
                        if (start < 20 && row[start] == '[')
                            ++start;
                        const char* text = *label == '[' ? label + 1 : label;
                        if (strlen(text) <= 20 - start &&
                            !memcmp(row + start, text, strlen(text)))
                        {
                            press();
                            return;
                        }
                    }
            turn(1);
        }
        fprintf(stderr, "No se encontro %s\n", label);
        assert(false);
    }
    void config()
    {
        choose("[CFG]");
    }
    void control()
    {
        config();
        choose("PID-Autotune");
    }
    void programs()
    {
        choose("[PRG]");
        choose("[Biblioteca]");
        choose("Programas");
    }
    void libraryMenu()
    {
        choose("[PRG]");
        choose("[Biblioteca]");
    }
    void combined(unsigned index, Phase phase)
    {
        s.program.selected = 0;
        s.program.count = 4;
        s.program.index = index;
        s.program.revision = 1;
        for (unsigned i = 0; i < 4; ++i)
        {
            unsigned id = library.programs[0].slots[i];
            s.program.steps[i] = {id, library.slots[id].temp, library.slots[id].hours};
        }
        s.temp = s.program.steps[index].temp;
        s.hours = s.program.steps[index].hours;
        s.phase = phase;
        s.program.wait = phase == Phase::Preheat ? 2 : 0;
        s.actual = phase == Phase::Preheat ? 65.4f : 79.6f;
        s.fan = true;
        draw();
    }
    void dump(const char* name)
    {
        draw();
        printf("{\"name\":\"%s\",\"version\":\"%s\",\"cells\":[", name, cfg::VERSION);
        for (unsigned y = 0; y < 4; ++y)
            for (unsigned x = 0; x < 20; ++x)
                printf("%s%u", y || x ? "," : "", (unsigned char)LiquidCrystal_I2C::cells[y][x]);
        printf("],\"glyphs\":[");
        for (unsigned g = 0; g < 8; ++g)
            for (unsigned y = 0; y < 8; ++y)
                printf("%s%u", g || y ? "," : "", LiquidCrystal_I2C::glyphs[g][y]);
        printf("],\"cursor\":[%d,%d,%d,%d]}\n", LiquidCrystal_I2C::row,
               LiquidCrystal_I2C::col, LiquidCrystal_I2C::visible, LiquidCrystal_I2C::blinking);
    }
};

int main()
{
    {
        Screen u;
        u.dump("principal");
        u.press();
        u.dump("editar-temperatura");
    }
    {
        Screen u;
        u.config();
        u.dump("cfg");
        u.choose("Reloj RTC");
        u.dump("reloj");
    }
    {
        Screen u;
        u.config();
        u.choose("WiFi");
        u.dump("wifi");
        portal = true;
        u.dump("portal");
    }
    {
        Screen u;
        u.config();
        u.choose("Tiempo");
        u.dump("tiempo");
    }
    {
        Screen u;
        u.libraryMenu();
        u.dump("menu-man");
        u.choose("Subprogramas");
        u.dump("subprogramas");
        u.choose("A ");
        u.dump("editar-subprograma");
    }
    {
        Screen u;
        u.programs();
        u.dump("programas");
        u.choose("P01");
        u.choose("Editar pasos");
        u.dump("editar-programa");
    }
    {
        Screen u;
        u.choose("[PRG]");
        u.dump("elegir-programa");
        u.choose("P01");
        u.dump("revisar-programa");
        u.turn(1);
        u.dump("total-programa");
    }
    {
        Screen u;
        strcpy(u.library.programs[0].name, "FRUTA123");
        u.programs();
        u.dump("programas-nombre");
        u.choose("P01");
        u.dump("entrada-programa-nombre");
    }
    {
        Screen u;
        u.combined(1, Phase::Preheat);
        u.dump("programa-en-marcha");
        fakeMillis += cfg::READING_VIEW_MS;
        u.dump("lectura-bajada");
    }
    {
        Screen u;
        u.s.phase = Phase::Running;
        u.s.actual = 59.4f;
        u.s.elapsedMs = 4680000;
        u.s.timeView = TimeView::Remaining;
        u.draw();
        fakeMillis += cfg::READING_VIEW_MS;
        u.dump("lectura-manual");
    }
    {
        Screen u;
        u.combined(0, Phase::Running);
        u.s.elapsedMs = 1800000;
        fakeMillis += cfg::READING_VIEW_MS;
        u.dump("lectura-programa");
    }
    {
        Screen u;
        u.s.phase = Phase::Running;
        u.draw();
        u.choose("[PARAR ]");
        u.dump("parar");
    }
    {
        Screen u;
        u.s.phase = Phase::SensorFault;
        u.s.sensorRecovered = true;
        u.dump("reset-sensor");
    }
    {
        Screen u;
        u.s.phase = Phase::Running;
        u.s.actual = 59.4f;
        u.draw();
        u.s.phase = Phase::Done;
        u.s.elapsedMs = 8u * 3600000u;
        u.s.cooling = u.s.fan = true;
        u.dump("fin-ciclo");
        u.press();
        u.dump("fin-cerrado");
    }
    {
        Screen u;
        u.control();
        u.dump("control-ssr");
        u.choose("Histeresis");
        u.dump("control-modos");
        u.choose("PI");
        u.dump("control-borrador");
        u.s.control = {ControlMode::Hysteresis, 32000, 60000, 60};
        u.dump("control-sin-guardar");
        u.choose("Iniciar autotune");
        u.dump("autotune-confirmar");
    }
    {
        Screen u;
        u.s.tune = TuneState::Running;
        u.s.tuneElapsed = 123000;
        u.dump("autotune-en-marcha");
    }
    {
        Screen u;
        u.s.tune = TuneState::Ready;
        // Ejemplo didactico exclusivo del dibujo, nunca se escribe al dispositivo.
        u.s.tuneResult = {ControlMode::Pi, 32000, 60000, 60};
        u.control();
        u.choose("Ver parametros");
        u.dump("autotune-listo");
    }
}
