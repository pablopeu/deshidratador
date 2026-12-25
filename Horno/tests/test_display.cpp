#include "../Display.h"
#include "TestDisplay.h"
#include <Wire.h>  // Doble nativo del bus
#include "../Version.h"
#include <cassert>
#include <cstdio>
#include <cstring>
uint32_t fakeMillis = 0;
bool fakeAP = false;
uint32_t fakeIP = 0;
bool networkAP()
{
    return fakeAP;
}
bool networkConnected()
{
    return fakeIP != 0;
}
uint32_t networkStationIP()
{
    return fakeIP;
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

void draw(Display& d, const Snapshot& s)
{
    fakeMillis += 250;
    d.render(s);
}

void openClock(Display& display, const Snapshot& state)
{
    display.rotate(3, state);  // CONFIG en la principal.
    display.press(state);
    display.press(state);
}

int main()
{
    Display d;
    Snapshot s{60, 8, 22.5f, 0, Phase::Idle, false, true, true, 0};
    beginTestDisplay(d);
    draw(d, s);
    assert(FakeLcd::cells[0][15] == '>');
    assert(!FakeLcd::visible && !FakeLcd::blinking);
    // Giro antihorario desde el primer foco: debe ir al ultimo y volver.
    d.rotate(-1, s);
    draw(d, s);
    assert(FakeLcd::cells[2][13] == '>');
    assert(FakeLcd::cells[0][15] == ' ');
    d.rotate(1, s);
    draw(d, s);
    assert(FakeLcd::cells[0][15] == '>');
    assert(!FakeLcd::visible && !FakeLcd::blinking);
    puts("PASS UI navigation both directions");

    // Edicion descendente, ascendente y saturacion del limite inferior.
    d.press(s);
    draw(d, s);
    assert(FakeLcd::blinking && !FakeLcd::visible);
    assert(FakeLcd::row == 0 && FakeLcd::col == 16);
    assert(FakeLcd::cells[0][15] == '>');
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
    assert(!FakeLcd::blinking);
    puts("PASS UI signed edit and limits");
    puts("PASS fixed focus marker and blinking edit block");

    // Reconocer falla mediante RESET y Si, sin emitir un inicio (EXCESO TEMP).
    s.phase = Phase::Overheat;
    s.sensorOK = true;
    d.rotate(2, s);
    d.press(s);
    d.rotate(1, s);
    d.press(s);
    assert(d.read(action, value) && action == Action::Acknowledge);
    puts("PASS UI fault acknowledge");

    // SensorFault no pide RESET: con lectura valida confirma y muestra REVISANDO.
    // El LCD no debe escribir texto sin cambios y solo una celda cuando cambia un digito.
    s.phase = Phase::SensorFault;
    s.sensorOK = true;
    draw(d, s);
    assert(!memcmp(FakeLcd::cells[3], "REVISANDO", 9));
    assert(!memcmp(FakeLcd::cells[2] + 1, "ESPERE]", 7));  // El foco marca > sobre [ESPERE].
    puts("PASS recovered sensor shows REVISANDO instead of asking for RESET");
    int n = FakeLcd::writes;
    draw(d, s);
    assert(FakeLcd::writes == n);
    s.actual = 22.6f;
    draw(d, s);
    assert(FakeLcd::writes == n + 1);
    puts("PASS LCD differential updates");
    // Consultar estado conectado sin abrir el AP; foco inicial Volver.
    s.phase = Phase::Idle;
    fakeIP = (192u << 24) | (168u << 16) | (1u << 8) | 123u;
    draw(d, s);
    const uint8_t wifiGlyph[] = {21, 21, 10, 0, 29, 16, 25, 17};
    const uint8_t glyph = (uint8_t)FakeLcd::cells[2][19];
    assert(FakeLcd::cells[2][17] == ']' && FakeLcd::cells[2][18] == ' ');
    assert(glyph > 0 && glyph < 8);
    assert(!memcmp(FakeLcd::glyphs[glyph], wifiGlyph, sizeof(wifiGlyph)));
    n = FakeLcd::writes;
    draw(d, s);
    assert(FakeLcd::writes == n);
    fakeAP = true;
    draw(d, s);
    assert(FakeLcd::cells[2][19] == 'A');
    fakeAP = false;
    fakeIP = 0;
    draw(d, s);
    assert(FakeLcd::cells[2][19] == '-');
    fakeIP = (192u << 24) | (168u << 16) | (1u << 8) | 123u;
    draw(d, s);
    assert((uint8_t)FakeLcd::cells[2][19] == glyph);
    puts("PASS custom WiFi glyph, AP/disconnected states and differential rendering");
    d.rotate(1, s);  // Inicio -> CONFIG.
    d.press(s);
    d.rotate(1, s);
    d.press(s);  // WiFi, sin abrir AP.
    draw(d, s);
    assert(!d.read(action, value));
    assert(!memcmp(FakeLcd::cells[1], "Red: CONECTADO", 14));
    assert(!memcmp(FakeLcd::cells[2], "IP: 192.168.1.123", 17));
    assert(FakeLcd::cells[3][12] == '>');
    puts("PASS WiFi connected status and real LAN IP");

    // Configuracion requiere elegir explicitamente Config.
    d.rotate(-1, s);
    d.press(s);
    assert(d.read(action, value) && action == Action::PortalOn);
    fakeAP = true;
    draw(d, s);
    assert(!memcmp(FakeLcd::cells[2], "IP: 192.168.4.1", 15));
    d.press(s);
    assert(d.read(action, value) && action == Action::PortalOff);
    fakeAP = false;
    draw(d, s);
    assert(!memcmp(FakeLcd::cells[2], "IP: 192.168.1.123", 17));
    assert(FakeLcd::cells[3][12] == '>');
    d.press(s);
    assert(!d.read(action, value));
    puts("PASS explicit AP start/stop and safe focus after close");

    fakeIP = 0;
    d.press(s);
    draw(d, s);
    assert(!memcmp(FakeLcd::cells[1], "Red: SIN CONEXION", 17));
    assert(!memcmp(FakeLcd::cells[2], "IP: --", 6));
    assert(!d.read(action, value));
    puts("PASS disconnected status does not open AP");
    // El borrador vence sin emitir una orden y vuelve a mostrar el valor vigente.
    Display edit;
    draw(edit, s);
    edit.press(s);
    edit.rotate(-100, s);
    fakeMillis += cfg::EDIT_TIMEOUT_MS;
    edit.render(s);
    assert(!FakeLcd::blinking && !edit.read(action, value));
    assert(!memcmp(FakeLcd::cells[0] + 16, "60", 2));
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
    beginTestDisplay(clockView);
    draw(clockView, s);
    assert(!memcmp(FakeLcd::cells[3] + 15, " 9:05", 5));
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 11, 28, 18, 5}) * 60;
    draw(clockView, s);
    assert(!memcmp(FakeLcd::cells[3] + 15, "18:05", 5));
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 11, 28, 0, 5}) * 60;
    draw(clockView, s);
    assert(!memcmp(FakeLcd::cells[3] + 15, " 0:05", 5));
    s.phase = Phase::SensorFault;
    draw(clockView, s);
    assert(!memcmp(FakeLcd::cells[3], "REVISANDO", 9));
    assert(!memcmp(FakeLcd::cells[3] + 16, "0:05", 4));
    clockView.rotate(-1, s);
    draw(clockView, s);
    assert(FakeLcd::cells[2][13] == '>');
    assert(!memcmp(FakeLcd::cells[3], "REVISANDO", 9));
    s.rtcOK = false;
    draw(clockView, s);
    assert(!memcmp(FakeLcd::cells[3] + 15, "--:--", 5));
    puts("PASS local 24-hour clock, no zero hour padding, invalid RTC and REVISANDO label");

    // Editar hora y minutos no toca el hardware hasta elegir Guardar.
    Display clockEdit;
    s.phase = Phase::Running;
    s.elapsedMs = 123456;
    s.rtcOK = true;
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 1, 31, 9, 5}) * 60;
    beginTestDisplay(clockEdit);
    openClock(clockEdit, s);
    clockEdit.press(s);  // Editar hora.
    clockEdit.rotate(9, s);
    draw(clockEdit, s);
    assert(FakeLcd::blinking);
    assert(!memcmp(FakeLcd::cells[2] + 5, "18", 2));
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
    puts(
        "PASS clock editor saves one UTC action only on explicit confirmation during a live cycle");

    // Fecha: enero 31 -> febrero bisiesto -> anio no bisiesto, sin fechas imposibles.
    Display calendar;
    beginTestDisplay(calendar);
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
    beginTestDisplay(cancelClock);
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
    fakeMillis += cfg::MENU_TIMEOUT_MS;
    cancelClock.render(s);
    assert(!cancelClock.read(action, value) && !FakeLcd::blinking);
    assert(!memcmp(FakeLcd::cells[2] + 9, "CFG]", 4));
    puts("PASS clock editor cancel and timeout leave RTC unchanged");
    // CONFIG sin titulo: cuatro opciones izquierdas y version/Ayuda/Volver a la derecha.
    Display menu;
    beginTestDisplay(menu);
    menu.rotate(3, s);
    draw(menu, s);
    assert(!memcmp(FakeLcd::cells[2] + 9, "CFG]", 4));
    menu.press(s);
    draw(menu, s);
    assert(!memcmp(FakeLcd::cells[0] + 1, "Reloj RTC", 9));
    assert(!memcmp(FakeLcd::cells[1] + 1, "WiFi", 4));
    assert(!memcmp(FakeLcd::cells[2] + 1, "PID-Autotune", 12));
    assert(!memcmp(FakeLcd::cells[3] + 1, "Tiempo", 6));
    assert(!memcmp(FakeLcd::cells[2] + 15, "Ayuda", 5));
    assert(!memcmp(FakeLcd::cells[3] + 14, "Volver", 6));
    char version[32];
    snprintf(version, sizeof(version), "v%s", cfg::VERSION);
    assert(!memcmp(FakeLcd::cells[1] + 20 - strlen(version), version, strlen(version)));
    assert(!menu.read(action, value));
    menu.rotate(-1, s);
    draw(menu, s);
    assert(FakeLcd::cells[3][13] == '>');
    menu.rotate(1, s);
    draw(menu, s);
    assert(FakeLcd::cells[0][0] == '>');
    menu.rotate(-1, s);
    menu.press(s);
    draw(menu, s);
    assert(!memcmp(FakeLcd::cells[2] + 9, "CFG]", 4));
    puts("PASS fixed CONFIG layout, right-aligned short version, return below and navigation wrap");

    // Duracion se ajusta desde la principal, sin pagina duplicada en CONFIG.
    Display setting;
    beginTestDisplay(setting);
    setting.rotate(1, s);
    setting.press(s);
    setting.rotate(2, s);
    setting.press(s);
    assert(setting.read(action, value) && action == Action::Hours && value == s.hours + 2);
    setting.press(s);
    setting.rotate(-100, s);
    setting.press(s);
    assert(setting.read(action, value) && action == Action::Hours && value == cfg::MIN_HOURS);
    puts("PASS duration editing remains on the main page with bounds");

    // El menu sigue visible antes de 5 s; al vencer retorna sin emitir acciones.
    Display timeout;
    beginTestDisplay(timeout);
    timeout.rotate(3, s);
    timeout.press(s);
    const uint32_t opened = fakeMillis;
    fakeMillis = opened + cfg::MENU_TIMEOUT_MS - 1;
    timeout.render(s);
    assert(!memcmp(FakeLcd::cells[0] + 1, "Reloj RTC", 9));
    fakeMillis = opened + cfg::MENU_TIMEOUT_MS;
    timeout.render(s);
    fakeMillis += 50;  // Respetar refresco diferencial maximo de 20 Hz.
    timeout.render(s);
    assert(!memcmp(FakeLcd::cells[0], "Real ", 5));
    assert(!timeout.read(action, value));
    puts("PASS CONFIG timeout returns to main at five seconds without commands");

    // La actividad renueva el plazo; la resta unsigned soporta rollover.
    Display activity;
    beginTestDisplay(activity);
    fakeMillis = 0xfffff000u;
    activity.rotate(3, s);
    activity.press(s);
    fakeMillis += 4500;
    activity.rotate(1, s);
    fakeMillis += 4500;
    activity.render(s);
    assert(!memcmp(FakeLcd::cells[0] + 1, "Reloj RTC", 9));
    fakeMillis += 500;
    activity.render(s);
    fakeMillis += 50;
    activity.render(s);
    assert(!memcmp(FakeLcd::cells[0], "Real ", 5));
    puts("PASS menu inactivity timer resets with encoder activity and handles millis rollover");

    // Volver a principal no cierra el portal: queda disponible para el telefono.
    Display apTimeout;
    beginTestDisplay(apTimeout);
    apTimeout.rotate(3, s);
    apTimeout.press(s);
    apTimeout.rotate(1, s);
    apTimeout.press(s);
    fakeAP = true;
    fakeMillis += cfg::MENU_TIMEOUT_MS;
    apTimeout.render(s);
    assert(!memcmp(FakeLcd::cells[0], "Real ", 5));
    assert(FakeLcd::cells[2][19] == 'A');
    assert(!apTimeout.read(action, value));
    fakeAP = false;
    puts("PASS WiFi page timeout returns to main without closing the manual portal");

    Display stopTimeout;
    beginTestDisplay(stopTimeout);
    s.phase = Phase::Running;
    stopTimeout.rotate(2, s);
    stopTimeout.press(s);
    stopTimeout.rotate(1, s);  // Si seleccionado, pero nunca confirmado.
    fakeMillis += cfg::MENU_TIMEOUT_MS;
    stopTimeout.render(s);
    assert(!stopTimeout.read(action, value));
    assert(!memcmp(FakeLcd::cells[0], "Real ", 5));
    puts("PASS stop confirmation timeout cancels without stopping the active cycle");
    // Selector de tiempo: solo pulsar aplica; Volver y timeout no guardan.
    Display mode;
    beginTestDisplay(mode);
    s.timeView = TimeView::Elapsed;
    mode.rotate(3, s);
    mode.press(s);
    mode.rotate(3, s);
    mode.press(s);
    draw(mode, s);
    assert(!memcmp(FakeLcd::cells[0], "Transcurrido", 12));
    assert(!memcmp(FakeLcd::cells[1], "Cuenta regresiva", 16));
    assert(!memcmp(FakeLcd::cells[2], "Hora de finalizacion", 20));
    assert(FakeLcd::visible && !FakeLcd::blinking);
    assert(FakeLcd::row == 0 && FakeLcd::col == 0);
    mode.rotate(1, s);
    assert(!mode.read(action, value));
    mode.press(s);
    assert(mode.read(action, value) && action == Action::SetTimeView && value == 1);
    s.timeView = TimeView::Remaining;  // Control confirma almacenamiento.
    mode.press(s);  // Entrar al selector otra vez desde CONFIG > Tiempo.
    draw(mode, s);
    assert(FakeLcd::visible && FakeLcd::row == 1);
    assert(!memcmp(FakeLcd::cells[2], "Hora de finalizacion", 20));
    mode.rotate(2, s);  // Volver.
    mode.press(s);
    assert(!mode.read(action, value));
    mode.press(s);
    mode.rotate(1, s);  // Seleccionar fin, sin confirmar.
    fakeMillis += cfg::MENU_TIMEOUT_MS;
    mode.render(s);
    assert(!mode.read(action, value) && s.timeView == TimeView::Remaining);
    assert(!memcmp(FakeLcd::cells[0], "Real ", 5));
    assert(!FakeLcd::visible);
    puts("PASS full-width time-mode labels, selection cursor, cancel and five-second timeout");

    Display times;
    beginTestDisplay(times);
    s.phase = Phase::Running;
    s.hours = 8;
    s.elapsedMs = 3600000;
    s.rtcOK = true;
    s.rtcStamp = (uint32_t)clockUTCMinutes({2026, 11, 28, 9, 5}) * 60;
    s.timeView = TimeView::Elapsed;
    draw(times, s);
    assert(!memcmp(FakeLcd::cells[1], "Pas  01:00", 10));
    s.timeView = TimeView::Remaining;
    draw(times, s);
    assert(!memcmp(FakeLcd::cells[1], "Res  07:00", 10));
    s.timeView = TimeView::Finish;
    draw(times, s);
    assert(!memcmp(FakeLcd::cells[1], "Fin  16:05", 10));
    s.rtcOK = false;
    draw(times, s);
    assert(!memcmp(FakeLcd::cells[1], "Fin  --:--", 10));
    assert(s.elapsedMs == 3600000 && s.phase == Phase::Running && s.hours == 8);
    puts("PASS main time modes share the same unchanged cycle counter and duration");
    Display checking;
    beginTestDisplay(checking);
    s.phase = Phase::SensorFault;
    s.sensorOK = false;
    s.sensorObserving = true;
    draw(checking, s);
    assert(!memcmp(FakeLcd::cells[2], "[ESPERE]", 8));
    assert(!memcmp(FakeLcd::cells[0] + 5, " ERR", 4));
    assert(!memcmp(FakeLcd::cells[3], "REVISANDO", 9));
    checking.rotate(2, s);
    checking.press(s);
    draw(checking, s);
    assert(!checking.read(action, value));
    assert(!memcmp(FakeLcd::cells[3], "REVISANDO", 9));
    s.sensorObserving = false;
    s.sensorOK = true;
    draw(checking, s);
    assert(!memcmp(FakeLcd::cells[3], "REVISANDO", 9));
    assert(!memcmp(FakeLcd::cells[2] + 1, "ESPERE]", 7));
    checking.press(s);
    draw(checking, s);
    assert(!checking.read(action, value));
    assert(!memcmp(FakeLcd::cells[3], "REVISANDO", 9));
    s.sensorOK = false;
    draw(checking, s);
    assert(!memcmp(FakeLcd::cells[3], "ERROR SENSOR", 12));
    puts("PASS sensor observation shows ESPERE/REVISANDO without local RESET dialog");

    Display cooling;
    beginTestDisplay(cooling);
    s.phase = Phase::Done;
    s.cooling = s.fan = true;
    s.relay = false;
    draw(cooling, s);
    assert(!memcmp(FakeLcd::cells[3], "ENFRIANDO", 9));
    assert(!memcmp(FakeLcd::cells[2], "[PARAR ]", 8));
    cooling.rotate(2, s);
    cooling.press(s);
    cooling.rotate(1, s);
    cooling.press(s);
    assert(cooling.read(action, value) && action == Action::Stop);
    s.phase = Phase::SensorFault;
    s.sensorOK = true;
    draw(cooling, s);
    assert(!memcmp(FakeLcd::cells[3], "REVISANDO", 9));
    assert(!memcmp(FakeLcd::cells[2] + 1, "PARAR ]", 7));
    s.cooling = s.fan = false;
    s.phase = Phase::Done;
    draw(cooling, s);
    assert(!memcmp(FakeLcd::cells[3], "FINALIZADO", 10));
    puts("PASS LCD cooldown ENFRIANDO, confirmed Stop, fault priority and completed state without heat");

    // SSR: borradores, confirmacion explicita y timeout sin acciones de control.
    Display control;
    beginTestDisplay(control);
    s.cooling = s.fan = false;
    s.phase = Phase::Idle;
    control.rotate(3, s);
    control.press(s);
    control.rotate(2, s);
    control.press(s);
    draw(control, s);
    assert(!memcmp(FakeLcd::cells[0] + 1, "Histeresis", 10));
    control.press(s);
    control.rotate(1, s); // PI como borrador, sin escritura.
    control.press(s);
    assert(!control.read(action, value));
    draw(control, s);
    assert(!memcmp(FakeLcd::cells[0] + 1, "PI Sin Calibrar", 15));
    s.control = {ControlMode::Hysteresis, 32000, 60000, 60};
    draw(control, s);
    assert(!memcmp(FakeLcd::cells[0] + 1, "PI Sin Guardar", 14));
    s.control.mode = ControlMode::Pi;
    draw(control, s);
    assert(!memcmp(FakeLcd::cells[0] + 1, "PI Calibrado", 12));
    s.tune = TuneState::Ready;
    s.tuneResult = s.control;
    draw(control, s);
    assert(!memcmp(FakeLcd::cells[0] + 1, "PI Sin Guardar", 14));
    s.tune = TuneState::None;
    s.control = {};
    control.rotate(1, s);
    control.press(s);
    control.rotate(100, s);
    draw(control, s);
    assert(FakeLcd::blinking && FakeLcd::col == 16);
    control.press(s);
    control.rotate(1, s);
    control.press(s);
    draw(control, s);
    assert(!memcmp(FakeLcd::cells[0], "AUTOTUNE A 75C?", 15));
    control.press(s); // No: vuelve sin emitir.
    assert(!control.read(action, value));
    control.press(s); // Otra vez confirmacion.
    control.rotate(1, s);
    control.press(s);
    assert(control.read(action, value) && action == Action::StartAutotune && value == 75);
    control.result(true, RejectReason::None);
    s.tune = TuneState::Running;
    s.tuneTarget = 75;
    s.tuneElapsed = 123000;
    draw(control, s);
    assert(!memcmp(FakeLcd::cells[3], "SINTONIZANDO", 12));
    assert(!memcmp(FakeLcd::cells[1], "AUTOTUNE 02:03", 14));
    control.press(s);
    control.rotate(1, s);
    control.press(s);
    assert(control.read(action, value) && action == Action::Stop);
    puts("PASS SSR LCD draft mode/temperature, 75 C bound, explicit tune confirmation, progress and protected Stop");

    // El RESET de sistema presenta el motivo que devuelve el controlador.
    Display system;
    beginTestDisplay(system);
    Snapshot blocked = s;
    blocked.phase = Phase::SystemFault;
    blocked.tune = TuneState::None;
    system.rotate(2, blocked);
    system.press(blocked);
    system.press(blocked);  // No inicial.
    assert(!system.read(action, value));
    system.press(blocked);
    system.rotate(1, blocked);
    system.press(blocked);
    assert(system.read(action, value) && action == Action::Acknowledge);
    system.result(false, RejectReason::Watchdog);
    draw(system, blocked);
    assert(!memcmp(FakeLcd::cells[1], "Watchdog no listo", 17));
    puts("PASS system RESET confirmation and visible health rejection");


    Display recovery;
    beginTestDisplay(recovery);
    Snapshot running = blocked;
    running.phase = Phase::Running;
    draw(recovery, running);
    const unsigned before = Wire.transactions;
    recovery.requestRecovery();
    fakeMillis += 5;
    assert(recovery.serviceRecovery() == Display::Recovery::InProgress);
    assert(Wire.address == cfg::LCD_ADDR);
    assert((Wire.bytes == std::vector<uint8_t>{0x38, 0x3c, 0x38}));
    for (unsigned step = 2; step <= 71; ++step)
    {
        fakeMillis += 5;
        assert(recovery.serviceRecovery() == (step < 71 ? Display::Recovery::InProgress
                                                       : Display::Recovery::Completed));
    }
    assert(Wire.transactions == before + 71);
    const int writesBeforeRedraw = FakeLcd::writes;
    draw(recovery, running);
    assert(FakeLcd::writes == writesBeforeRedraw + 80);
    assert(!recovery.read(action, value));
    assert(recovery.recoveries() == 2 && recovery.busErrors() == 0);

    recovery.requestRecovery();
    Wire.error = 2;
    fakeMillis += 5;
    const unsigned beforeFailure = Wire.transactions;
    assert(recovery.serviceRecovery() == Display::Recovery::Failed);
    fakeMillis += 499;
    assert(recovery.serviceRecovery() == Display::Recovery::InProgress &&
           Wire.transactions == beforeFailure + 1);
    Wire.error = 0;
    ++fakeMillis;
    assert(recovery.serviceRecovery() == Display::Recovery::InProgress);
    assert(Wire.transactions == beforeFailure + 2 && Wire.bytes.size() == 3);
    // El diagnostico cuenta la transmision fallida; la resincronizacion al completarse.
    assert(recovery.busErrors() == 1 && recovery.recoveries() == 2);
    puts("PASS LCD resync uses bounded bus steps, redraws and retries a NACK after backoff");

    Display lostWrite;
    beginTestDisplay(lostWrite);
    assert(lostWrite.recoveries() == 1 && lostWrite.busErrors() == 0);
    const int beforeLostWrite = FakeLcd::writes;
    const unsigned beforeFrame = Wire.transactions;
    Wire.error = 2;
    Wire.failAt = beforeFrame + 2;
    draw(lostWrite, running);
    assert(Wire.transactions == beforeFrame + 2 && FakeLcd::writes == beforeLostWrite + 4);
    Wire.error = 0;
    Wire.failAt = 0;
    for (unsigned step = 1; step <= 71; ++step)
    {
        fakeMillis += 5;
        assert(lostWrite.serviceRecovery() == (step == 71 ? Display::Recovery::Completed
                                                         : Display::Recovery::InProgress));
    }
    const int beforeRecoveredDraw = FakeLcd::writes;
    draw(lostWrite, running);
    assert(FakeLcd::writes == beforeRecoveredDraw + 80);
    assert(lostWrite.busErrors() == 1 && lostWrite.recoveries() == 2);
    puts("PASS LCD frame NACK aborts the write, initiates recovery and redraws all 80 cells");

    Wire.error = 3;
    Wire.failCommand = 0x0d;
    lostWrite.press(running);  // Editar temperatura activa el parpadeo.
    draw(lostWrite, running);
    assert(lostWrite.recovering() && !FakeLcd::blinking);
    Wire.error = 0;
    Wire.failCommand = 0;
    for (unsigned step = 1; step <= 71; ++step)
    {
        fakeMillis += 5;
        lostWrite.serviceRecovery();
    }
    draw(lostWrite, running);
    assert(!lostWrite.recovering() && FakeLcd::blinking && !lostWrite.read(action, value));
    assert(lostWrite.busErrors() == 2 && lostWrite.recoveries() == 3);
    puts("PASS LCD cursor NACK schedules recovery and preserves the active edit");

    Display tuneTimeout;
    beginTestDisplay(tuneTimeout);
    Snapshot tuneSetup = running;
    tuneSetup.phase = Phase::Idle;
    tuneSetup.tune = TuneState::None;
    tuneTimeout.rotate(3, tuneSetup);
    tuneTimeout.press(tuneSetup);
    tuneTimeout.rotate(2, tuneSetup);
    tuneTimeout.press(tuneSetup);
    tuneTimeout.rotate(2, tuneSetup);
    tuneTimeout.press(tuneSetup);
    const uint32_t confirmationOpened = fakeMillis;
    draw(tuneTimeout, tuneSetup);
    fakeMillis = confirmationOpened + cfg::CONTROL_MENU_TIMEOUT_MS - 200;
    tuneTimeout.render(tuneSetup);
    assert(!memcmp(FakeLcd::cells[0], "AUTOTUNE A ", 11));
    fakeMillis = confirmationOpened + cfg::CONTROL_MENU_TIMEOUT_MS;
    tuneTimeout.render(tuneSetup);
    assert(FakeLcd::cells[2][8] == '>');
    assert(!tuneTimeout.read(action, value));
    puts("PASS autotune confirmation has 15 seconds and expires to CFG without starting");

}
