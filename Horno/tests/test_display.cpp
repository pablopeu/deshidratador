#include "../Display.h"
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
    assert(!memcmp(LiquidCrystal_I2C::cells[3]+4, "RESET SENSOR", 12));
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
    d.rotate(1, s);  // Inicio -> WiFi
    d.press(s);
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
}
