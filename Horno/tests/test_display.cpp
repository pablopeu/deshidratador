#include "../Display.h"
#include "../Version.h"
#include <cassert>
#include <cstdio>
#include <cstring>
uint32_t fakeMillis = 0;
bool fakeAP = false;
uint32_t fakeIP = 0;
bool networkAP() { return fakeAP; }
bool networkConnected() { return fakeIP != 0; }
uint32_t networkStationIP() { return fakeIP; }
bool networkBotReady() { return false; }
bool networkOTAUpdating() { return false; }
unsigned networkOTAProgress() { return 0; }

void draw(Display& d, const Snapshot& s)
{
    fakeMillis += 250;
    d.render(s);
}

void openClock(Display& display, const Snapshot& state)
{
    display.rotate(3, state);  // CONFIG en la principal.
    display.press(state);
    display.rotate(3, state);  // Reloj RTC en el menu.
    display.press(state);
}

int main()
{
    Display d;
    Snapshot s{60, 8, 22.5f, 0, Phase::Idle, false, true, true, 0};
    d.begin();
    draw(d, s);
    assert(LiquidCrystal_I2C::cells[0][5] == '>');
    assert(!LiquidCrystal_I2C::visible && !LiquidCrystal_I2C::blinking);
    // Giro antihorario desde el primer foco: debe ir al ultimo y volver.
    d.rotate(-1, s);
    draw(d, s);
    assert(LiquidCrystal_I2C::cells[3][3] == '>');
    assert(LiquidCrystal_I2C::cells[0][5] == ':');
    d.rotate(1, s);
    draw(d, s);
    assert(LiquidCrystal_I2C::cells[0][5] == '>');
    assert(!LiquidCrystal_I2C::visible && !LiquidCrystal_I2C::blinking);
    puts("PASS UI navigation both directions");

    // Edicion descendente, ascendente y saturacion del limite inferior.
    d.press(s);
    draw(d, s);
    assert(LiquidCrystal_I2C::blinking && !LiquidCrystal_I2C::visible);
    assert(LiquidCrystal_I2C::row == 0 && LiquidCrystal_I2C::col == 6);
    assert(LiquidCrystal_I2C::cells[0][5] == '>');
    d.rotate(-2, s);
    d.rotate(1, s);
    d.press(s);
    Action action;
    int value;
    assert(d.read(action, value) && action == Action::Temp && value == 59);
    d.press(s);
    d.rotate(-100, s);
    d.press(s);
    assert(d.read(action, value) && action == Action::Temp && value == cfg::MIN_TEMP);
    draw(d, s);
    assert(!LiquidCrystal_I2C::blinking);
    puts("PASS UI signed edit and limits");
    puts("PASS fixed focus marker and blinking edit block");

    // Reconocer falla mediante RESET y Si, sin emitir un inicio.
    s.phase = Phase::SensorFault;
    d.rotate(2, s);
    d.press(s);
    d.rotate(1, s);
    d.press(s);
    assert(d.read(action, value) && action == Action::Acknowledge);
    puts("PASS UI fault acknowledge");

    // El LCD no debe escribir texto sin cambios y solo una celda cuando cambia un digito.
    draw(d, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+1, "RESET SENSOR", 12));
    puts("PASS recovered sensor shows RESET SENSOR while fault remains latched");
    int n = LiquidCrystal_I2C::writes;
    draw(d, s);
    assert(LiquidCrystal_I2C::writes == n);
    s.actual = 22.6f;
    draw(d, s);
    assert(LiquidCrystal_I2C::writes == n + 1);
    puts("PASS LCD differential updates");
    // Consultar estado conectado sin abrir el AP; foco inicial Volver.
    s.phase = Phase::Idle;
    fakeIP = (192u << 24) | (168u << 16) | (1u << 8) | 123u;
    draw(d, s);
    const uint8_t wifiGlyph[] = {21, 21, 10, 0, 29, 16, 25, 17};
    const uint8_t glyph = (uint8_t)LiquidCrystal_I2C::cells[2][18];
    assert(glyph > 0 && glyph < 8);
    assert(!memcmp(LiquidCrystal_I2C::glyphs[glyph], wifiGlyph, sizeof(wifiGlyph)));
    n = LiquidCrystal_I2C::writes;
    draw(d, s);
    assert(LiquidCrystal_I2C::writes == n);
    fakeAP = true;
    draw(d, s);
    assert(LiquidCrystal_I2C::cells[2][18] == 'A');
    fakeAP = false;
    fakeIP = 0;
    draw(d, s);
    assert(LiquidCrystal_I2C::cells[2][18] == '-');
    fakeIP = (192u << 24) | (168u << 16) | (1u << 8) | 123u;
    draw(d, s);
    assert((uint8_t)LiquidCrystal_I2C::cells[2][18] == glyph);
    puts("PASS custom WiFi glyph, AP/disconnected states and differential rendering");
    d.rotate(1, s);  // Inicio -> CONFIG.
    d.press(s);
    d.rotate(2, s);
    d.press(s);  // WiFi, sin abrir AP.
    draw(d, s);
    assert(!d.read(action, value));
    assert(!memcmp(LiquidCrystal_I2C::cells[1], "Red: CONECTADO", 14));
    assert(!memcmp(LiquidCrystal_I2C::cells[2], "IP: 192.168.1.123", 17));
    assert(LiquidCrystal_I2C::cells[3][12] == '>');
    puts("PASS WiFi connected status and real LAN IP");

    // Configuracion requiere elegir explicitamente Config.
    d.rotate(-1, s);
    d.press(s);
    assert(d.read(action, value) && action == Action::PortalOn);
    fakeAP = true;
    draw(d, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[2], "IP: 192.168.4.1", 15));
    d.press(s);
    assert(d.read(action, value) && action == Action::PortalOff);
    fakeAP = false;
    draw(d, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[2], "IP: 192.168.1.123", 17));
    assert(LiquidCrystal_I2C::cells[3][12] == '>');
    d.press(s);
    assert(!d.read(action, value));
    puts("PASS explicit AP start/stop and safe focus after close");

    fakeIP = 0;
    d.press(s);
    draw(d, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[1], "Red: SIN CONEXION", 17));
    assert(!memcmp(LiquidCrystal_I2C::cells[2], "IP: --", 6));
    assert(!d.read(action, value));
    puts("PASS disconnected status does not open AP");
    // El borrador vence sin emitir una orden y vuelve a mostrar el valor vigente.
    Display edit;
    draw(edit, s);
    edit.press(s);
    edit.rotate(-100, s);
    fakeMillis += cfg::EDIT_TIMEOUT_MS;
    edit.render(s);
    assert(!LiquidCrystal_I2C::blinking && !edit.read(action, value));
    assert(!memcmp(LiquidCrystal_I2C::cells[0]+6, "60", 2));
    puts("PASS UI edit timeout cancels unconfirmed changes");

    // Confirmacion local: No no emite parada; Si emite exactamente una orden.
    Display stopping;
    s.phase = Phase::Running;
    stopping.rotate(2, s);
    stopping.press(s);
    stopping.press(s);
    assert(!stopping.read(action, value));
    stopping.press(s);
    stopping.rotate(1, s);
    stopping.press(s);
    assert(stopping.read(action, value) && action == Action::Stop);
    assert(!stopping.read(action, value));
    puts("PASS UI stop requires explicit confirmation");

    // Reloj local de 24 horas alineado al borde, sin cero delante de la hora.
    Display clockView;
    s.phase = Phase::Idle;
    s.rtcPresent = s.rtcOK = true;
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 11, 28, 9, 5}) * 60;
    clockView.begin();
    draw(clockView, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+15, " 9:05", 5));
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 11, 28, 18, 5}) * 60;
    draw(clockView, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+15, "18:05", 5));
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 11, 28, 0, 5}) * 60;
    draw(clockView, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+15, " 0:05", 5));
    s.phase = Phase::SensorFault;
    draw(clockView, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+1, "RESET SENSOR", 12));
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+16, "0:05", 4));
    clockView.rotate(-1, s);
    draw(clockView, s);
    assert(LiquidCrystal_I2C::cells[3][0] == '>');
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+1, "RESET SENSOR", 12));
    s.rtcOK = false;
    draw(clockView, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+15, "--:--", 5));
    puts("PASS local 24-hour clock, no zero hour padding, invalid RTC and full fault label");

    // Editar hora y minutos no toca el hardware hasta elegir Guardar.
    Display clockEdit;
    s.phase = Phase::Running;
    s.elapsedMs = 123456;
    s.rtcOK = true;
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 1, 31, 9, 5}) * 60;
    clockEdit.begin();
    openClock(clockEdit, s);
    clockEdit.press(s);  // Editar hora.
    clockEdit.rotate(9, s);
    draw(clockEdit, s);
    assert(LiquidCrystal_I2C::blinking);
    assert(!memcmp(LiquidCrystal_I2C::cells[2]+5, "18", 2));
    clockEdit.press(s);
    assert(!clockEdit.read(action, value));
    clockEdit.rotate(1, s);
    clockEdit.press(s);
    clockEdit.rotate(7, s);
    clockEdit.press(s);
    assert(!clockEdit.read(action, value));
    clockEdit.rotate(4, s);
    clockEdit.press(s);
    assert(clockEdit.read(action, value) && action == Action::SetClock);
    assert(value == clockUTCMinutes({2026, 1, 31, 18, 12}));
    assert(!clockEdit.read(action, value));
    assert(s.phase == Phase::Running && s.elapsedMs == 123456);
    puts("PASS clock editor saves one UTC action only on explicit confirmation during a live cycle");

    // Fecha: enero 31 -> febrero bisiesto -> anio no bisiesto, sin fechas imposibles.
    Display calendar;
    calendar.begin();
    s.rtcStamp = (uint32_t)clockUTCMinutes({2024, 1, 31, 9, 5}) * 60;
    openClock(calendar, s);
    calendar.rotate(3, s);
    calendar.press(s);
    calendar.rotate(1, s);
    calendar.press(s);
    calendar.rotate(1, s);
    calendar.press(s);
    calendar.rotate(1, s);
    calendar.press(s);
    calendar.rotate(1, s);
    calendar.press(s);
    assert(calendar.read(action, value) && action == Action::SetClock);
    assert(value == clockUTCMinutes({2025, 2, 28, 9, 5}));
    puts("PASS date editor clamps day for month and leap-year changes");

    // Volver o timeout descartan todos los cambios, incluso campos confirmados.
    Display cancelClock;
    cancelClock.begin();
    openClock(cancelClock, s);
    cancelClock.press(s);
    cancelClock.rotate(1, s);
    cancelClock.press(s);
    cancelClock.rotate(-1, s);  // Volver.
    cancelClock.press(s);
    assert(!cancelClock.read(action, value));
    cancelClock.press(s);  // Entrar otra vez a Reloj.
    cancelClock.press(s);
    cancelClock.rotate(1, s);
    fakeMillis += cfg::EDIT_TIMEOUT_MS;
    cancelClock.render(s);
    assert(!cancelClock.read(action, value) && !LiquidCrystal_I2C::blinking);
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+1, "Reloj RTC", 9));
    puts("PASS clock editor cancel and timeout leave RTC unchanged");
    // CONFIG desplaza tres filas, navega en ambos sentidos y termina con version.
    Display menu;
    menu.begin();
    menu.rotate(3, s);
    draw(menu, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[2]+10, "CONFIG]", 7));
    menu.press(s);
    draw(menu, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[1]+1, "Temperatura:", 12));
    assert(!menu.read(action, value));
    menu.rotate(-1, s);
    draw(menu, s);
    char version[32];
    snprintf(version, sizeof(version), "Version %s", cfg::VERSION);
    assert(LiquidCrystal_I2C::cells[3][0] == '>');
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+1, version, strlen(version)));
    menu.press(s);
    assert(!menu.read(action, value));
    menu.rotate(1, s);
    draw(menu, s);
    assert(LiquidCrystal_I2C::cells[1][0] == '>');
    menu.rotate(-2, s);  // Volver.
    menu.press(s);
    draw(menu, s);
    assert(!memcmp(LiquidCrystal_I2C::cells[2]+10, "CONFIG]", 7));
    puts("PASS CONFIG scroll, wrap in both directions, return and final runtime version row");

    // Los ajustes del menu requieren Guardar y admiten Volver/timeout sin acciones.
    Display setting;
    setting.begin();
    setting.rotate(3, s);
    setting.press(s);
    setting.press(s);  // Temperatura.
    setting.rotate(2, s);
    setting.press(s);  // Confirmar campo.
    assert(!setting.read(action, value));
    setting.press(s);  // Guardar.
    assert(setting.read(action, value) && action == Action::Temp && value == s.temp + 2);
    setting.rotate(1, s);
    setting.press(s);  // Duracion.
    setting.rotate(-2, s);
    setting.press(s);
    setting.rotate(1, s);  // Volver, descartar.
    setting.press(s);
    assert(!setting.read(action, value));
    setting.press(s);  // Duracion de nuevo.
    setting.rotate(2, s);
    setting.press(s);
    setting.press(s);
    assert(setting.read(action, value) && action == Action::Hours && value == s.hours + 2);
    setting.press(s);
    setting.rotate(1, s);
    fakeMillis += cfg::EDIT_TIMEOUT_MS;
    setting.render(s);
    assert(!setting.read(action, value) && !LiquidCrystal_I2C::blinking);
    puts("PASS CONFIG setpoint edits save explicitly; return and timeout discard drafts");
}
