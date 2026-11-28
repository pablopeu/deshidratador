#include "Display.h"
#include "Version.h"
#include <stdio.h>  // C/C++ standard library (no Arduino library to install)
#include <string.h>  // C/C++ standard library (no Arduino library to install)

namespace
{
// CGRAM 1: icono WiFi del usuario. Evitar 0 para no introducir NUL en las filas.
constexpr uint8_t WIFI_CONNECTED_CHAR = 1;
uint8_t wifiConnectedGlyph[] = {
    0b10101,
    0b10101,
    0b01010,
    0b00000,
    0b11101,
    0b10000,
    0b11001,
    0b10001
};
// Coordenadas LCD base cero: fila 0..3, columna 0..19, ancho en caracteres.
struct Field
{
    uint8_t row, col, width;
};
// Orden de navegacion: temperatura, horas, inicio/parada, CONFIG y estado. Mantener este orden si
// se cambia el layout.
constexpr Field mainFields[] = {
    {0,  6,  2}, // Temperatura objetivo
    {1,  6,  2}, // Horas objetivo
    {2,  0,  8}, // Inicio / parar / reset
    {2,  9,  8}, // CONFIG
    {3,  0, 20}  // Estado
};
constexpr Field wifiFields[] = {{3, 0, 11}, {3, 12, 8}};
constexpr Field statusFields[] = {{3, 0, 8}};
constexpr Field adjustFields[] = {{1, 6, 2}, {3, 0, 9}, {3, 12, 8}};
constexpr int CONFIG_ITEMS = 7;
// Hora/minuto primero; despues fecha, guardar y volver.
constexpr Field clockFields[] = {
    {2, 5, 2}, {2, 8, 2}, {1, 6, 2}, {1, 9, 2}, {1, 12, 4}, {3, 0, 9}, {3, 12, 8}
};
constexpr Field confirmFields[] = {{2, 0, 4}, {2, 14, 4}};
// Plantillas de 20 caracteres. Al mover un campo, actualizar tambien sus coordenadas de
// renderizado.
constexpr const char* mainTemplate[] = {
    "T.Set:00C Real:    C",
    "H.Set:00h Pas:00:00 ",
    "[INICIO] [CONFIG] - ",
    "Est:                "
};
// Limpiar el campo antes de escribir; recortar al borde de 20 columnas.
void put(char* row, int pos, int width, const char* text)
{
    for (int i = 0; i < width && pos + i < 20; i++)
        row[pos + i] = ' ';
    for (int i = 0; i < width && pos + i < 20 && text[i]; i++)
        row[pos + i] = text[i];
}

void number(char* row, Field f, int n)
{
    char b[12];
    snprintf(b, sizeof(b), "%02d", n);
    put(row, f.col, f.width, b);
}

int& clockField(ClockFields& fields, int index)
{
    switch (index)
    {
        case 0:
            return fields.hour;
        case 1:
            return fields.minute;
        case 2:
            return fields.day;
        case 3:
            return fields.month;
        default:
            return fields.year;
    }
}

const char* mainState(const Snapshot& s)
{
    if (s.phase == Phase::SensorFault && s.sensorOK)
        return "RESET SENSOR";
    if (s.phase == Phase::Overheat)
        return "EXCESO TEMP";
    return phaseName(s.phase);
}

void clampClockDay(ClockFields& fields)
{
    const int days = clockMonthDays(fields.year, fields.month);
    if (fields.day > days)
        fields.day = days;
}
}  // namespace
void Display::begin()
{
    lcd.init();
    lcd.createChar(WIFI_CONNECTED_CHAR, wifiConnectedGlyph);
    lcd.backlight();
    lcd.clear();
    lcd.noCursor();
    lcd.noBlink();
}

// Edicion: modificar borrador y limitar rango. Navegacion: recorrer campos circularmente.
void Display::rotate(int d, const Snapshot& s)
{
    (void)s;
    interacted = millis();
    force = true;
    if (editing)
    {
        if (page == Clock)
        {
            const int low[] = {0, 0, 1, 1, 2024};
            const int high[] = {23, 59, clockMonthDays(clockDraft.year, clockDraft.month), 12, 2098};
            draft = constrain(draft + d, low[focus], high[focus]);
            return;
        }
        const bool temp = page == Adjust ? adjustKind == 0 : focus == 0;
        draft = constrain(draft + d, temp ? cfg::MIN_TEMP : cfg::MIN_HOURS,
                          temp ? cfg::MAX_TEMP : cfg::MAX_HOURS);
        return;
    }
    int count = page == Main ? 5 : page == Clock ? 7 : page == Config ? CONFIG_ITEMS :
                page == Adjust ? 3 : page == Status ? 1 : 2;
    focus = (focus + d % count + count) % count;
}

// Confirmar borrador o ejecutar accion de menu. La orden real se consume desde Horno.ino.
void Display::press(const Snapshot& s)
{
    interacted = millis();
    force = true;
    if (page == Main)
    {
        if (editing)
        {
            emit(focus == 0 ? Action::Temp : Action::Hours, draft);
            editing = false;
        }
        else if (focus < 2)
        {
            draft = focus == 0 ? s.temp : s.hours;
            editing = true;
        }
        else if (focus == 2)
        {
            if (active(s.phase))
                navigate(StopConfirm);
            else if (fault(s.phase))
                navigate(FaultConfirm);
            else
                emit(Action::Start);
        }
        else if (focus == 3)
            navigate(Config);
        else
        {
            statusFromConfig = false;
            navigate(Status);
        }
    }
    else if (page == Config)
    {
        if (focus < 2)
        {
            adjustKind = focus;
            draft = focus == 0 ? s.temp : s.hours;
            navigate(Adjust);
            editing = true;
        }
        else if (focus == 2)
        {
            // Consultar WiFi no abre el AP; el foco inicial es Volver.
            wifiWasAP = networkAP();
            navigate(Wifi, 1);
        }
        else if (focus == 3 && s.rtcPresent)
        {
            clockDraft = localClockFields(s.rtcStamp);
            navigate(Clock);
        }
        else if (focus == 4)
        {
            statusFromConfig = true;
            navigate(Status);
        }
        else if (focus == 5)
            navigate(Main, 3);
        // La ultima fila (version) es informativa, no ejecuta acciones.
    }
    else if (page == Adjust)
    {
        if (editing)
        {
            editing = false;
            focus = 1;
        }
        else if (focus == 0)
            editing = true;
        else
        {
            if (focus == 1)
                emit(adjustKind == 0 ? Action::Temp : Action::Hours, draft);
            navigate(Config, adjustKind);
        }
    }
    else if (page == Wifi)
    {
        if (focus == 0)
            emit(networkAP() ? Action::PortalOff : Action::PortalOn);
        else
            navigate(Config, 2);
    }
    else if (page == Status)
    {
        navigate(statusFromConfig ? Config : Main, 4);
    }
    else if (page == Clock)
    {
        if (focus < 5)
        {
            if (editing)
            {
                clockField(clockDraft, focus) = draft;
                clampClockDay(clockDraft);
                editing = false;
            }
            else
            {
                draft = clockField(clockDraft, focus);
                editing = true;
            }
        }
        else
        {
            if (focus == 5)
                emit(Action::SetClock, clockUTCMinutes(clockDraft));
            navigate(Config, 3);
        }
    }
    else
    {
        if (focus == 1)
            emit(page == StopConfirm ? Action::Stop : Action::Acknowledge);
        navigate(Main, 2);
    }
}

// Entregar una accion pendiente una sola vez.
bool Display::read(Action& a, int& v)
{
    if (!pending)
        return false;
    pending = false;
    a = action;
    v = value;
    return true;
}

// Actualizar solo tramos de caracteres modificados, no filas completas.
void Display::writeChanges(char (&rows)[4][21])
{
    for (int row = 0; row < 4; ++row)
    {
        int col = 0;
        while (col < 20)
        {
            if (rows[row][col] == previous[row][col])
            {
                ++col;
                continue;
            }

            // Agrupar caracteres consecutivos para ahorrar comandos setCursor.
            lcd.setCursor(col, row);
            cursorRow = cursorCol = -1;
            do
            {
                lcd.write((uint8_t)rows[row][col]);
                previous[row][col] = rows[row][col];
                ++col;
            } while (col < 20 && rows[row][col] != previous[row][col]);
        }
    }
}

// Restaurar cursor solo cuando cambie de sitio o se haya escrito texto.
void Display::updateCursor(bool visible, bool blink, int col, int row)
{
    if ((visible || blink) && (cursorRow != row || cursorCol != col))
    {
        lcd.setCursor(col, row);
        cursorRow = row;
        cursorCol = col;
    }
    if (cursorVisible != visible)
    {
        if (visible)
            lcd.cursor();
        else
            lcd.noCursor();
        cursorVisible = visible;
    }
    if (cursorBlink != blink)
    {
        if (blink)
            lcd.blink();
        else
            lcd.noBlink();
        cursorBlink = blink;
    }
}

// Refrescar hasta 20 veces/s al interactuar; en reposo cada 200 ms.
void Display::render(const Snapshot& s)
{
    uint32_t now = millis();
    if (page == Clock && now - interacted >= cfg::EDIT_TIMEOUT_MS)
        navigate(Config, 3);
    if (page == Adjust && now - interacted >= cfg::EDIT_TIMEOUT_MS)
        navigate(Config, adjustKind);
    if (editing && now - interacted >= cfg::EDIT_TIMEOUT_MS)
    {
        editing = false;
        force = true;
    }
    if (now - lastDraw < (force ? 50u : 200u))
        return;
    force = false;
    lastDraw = now;
    char rows[4][21];
    for (auto& r : rows)
    {
        memset(r, ' ', 20);
        r[20] = 0;
    }
    char b[40];
    Field selected{};
    // OTA tiene prioridad visual sobre cualquier pagina. Ocultar cursor mientras dure la
    // transferencia.
    if (networkOTAUpdating())
    {
        put(rows[0], 0, 20, "ACTUALIZANDO FW");
        snprintf(b, sizeof(b), "OTA: %u%%", networkOTAProgress());
        put(rows[1], 0, 20, b);
        put(rows[2], 0, 20, "HORNO BLOQUEADO");
        put(rows[3], 0, 20, "NO DESCONECTAR");
        writeChanges(rows);
        updateCursor(false, false, 0, 0);
        return;
    }

    // Pantalla principal: los campos editables y las lecturas tienen posiciones independientes.
    if (page == Main)
    {
        for (int i = 0; i < 4; i++)
            put(rows[i], 0, 20, mainTemplate[i]);
        number(rows[0], mainFields[0], editing && focus == 0 ? draft : s.temp);
        number(rows[1], mainFields[1], editing && focus == 1 ? draft : s.hours);
        if (s.sensorOK)
            snprintf(b, sizeof(b), (s.actual < -9.9f || s.actual >= 99.95f) ? "%4.0f" : "%4.1f",
                     s.actual);
        else
            snprintf(b, sizeof(b), " ERR");
        put(rows[0], 15, 4, b);
        // Tiempo transcurrido en formato HH:MM, calculado desde milisegundos.
        unsigned long m = s.elapsedMs / 60000u;
        snprintf(b, sizeof(b), "%02lu:%02lu", m / 60, m % 60);
        put(rows[1], 14, 5, b);
        put(rows[2], 0, 8, active(s.phase) ? "[PARAR ]" : fault(s.phase) ? "[RESET ]" : "[INICIO]");
        rows[2][18] = networkAP() ? 'A' : networkConnected() ? (char)WIFI_CONNECTED_CHAR : '-';
        // Reservar la esquina para el reloj sin ocultar fallas ni RESET SENSOR.
        const char* state = mainState(s);
        if (strlen(state) > 10)
        {
            put(rows[3], 0, 15, "");
            put(rows[3], 1, 13, state);
        }
        else
            put(rows[3], 4, 10, state);
        char clock[6];
        formatClock(s.rtcOK ? s.rtcStamp : 0, clock);
        put(rows[3], 20 - strlen(clock), strlen(clock), clock);
        selected = mainFields[focus];
    }
    else if (page == Wifi)
    {
        const bool portal = networkAP();
        const uint32_t ip = networkStationIP();
        // Al cerrarse el portal, volver al foco neutro para evitar reabrirlo
        // accidentalmente con la siguiente pulsacion.
        if (wifiWasAP && !portal)
            focus = 1;
        wifiWasAP = portal;
        if (portal)
        {
            put(rows[0], 0, 20, "WIFI: CONFIGURANDO");
            put(rows[1], 0, 20, "AP: Horno-Setup");
            put(rows[2], 0, 20, "IP: 192.168.4.1");
            put(rows[3], 0, 20, "[Cerrar AP] [Volver]");
        }
        else
        {
            put(rows[0], 0, 20, "WIFI: ESTADO");
            put(rows[1], 0, 20, ip ? "Red: CONECTADO" : "Red: SIN CONEXION");
            if (ip)
            {
                snprintf(b, sizeof(b), "IP: %u.%u.%u.%u", (unsigned)(ip >> 24),
                         (unsigned)((ip >> 16) & 255), (unsigned)((ip >> 8) & 255),
                         (unsigned)(ip & 255));
                put(rows[2], 0, 20, b);
            }
            else
                put(rows[2], 0, 20, "IP: --");
            put(rows[3], 0, 20, "[Config.]   [Volver]");
        }
        selected = wifiFields[focus];
    }
    else if (page == Status)
    {
        put(rows[0], 0, 20, s.phase == Phase::SensorFault && s.sensorOK
                               ? "RESET SENSOR" : phaseName(s.phase));
        snprintf(b, sizeof(b), "Calef:%s Vent:%s", s.relay ? "ON" : "OFF", s.relay ? "ON" : "OFF");
        put(rows[1], 0, 20, b);
        snprintf(b, sizeof(b), "DS:%s R:%s Bot:%s", s.sensorOK ? "OK" : "ERR",
                 s.rtcOK ? "OK" : "ERR", networkBotReady() ? "OK" : "NO");
        put(rows[2], 0, 20, b);
        put(rows[3], 0, 20, "[Volver]");
        selected = statusFields[focus];
    }
    else if (page == Config)
    {
        if (focus < configTop)
            configTop = focus;
        if (focus >= configTop + 3)
            configTop = focus - 2;
        snprintf(b, sizeof(b), "CONFIGURACION %d/%d", focus + 1, CONFIG_ITEMS);
        put(rows[0], 0, 20, b);
        for (int row = 0; row < 3 && configTop + row < CONFIG_ITEMS; ++row)
        {
            switch (configTop + row)
            {
                case 0:
                    snprintf(b, sizeof(b), "Temperatura: %d C", s.temp);
                    break;
                case 1:
                    snprintf(b, sizeof(b), "Duracion: %d h", s.hours);
                    break;
                case 2:
                    snprintf(b, sizeof(b), "WiFi");
                    break;
                case 3:
                    snprintf(b, sizeof(b), s.rtcPresent ? "Reloj RTC" : "Reloj (sin RTC)");
                    break;
                case 4:
                    snprintf(b, sizeof(b), "Estado");
                    break;
                case 5:
                    snprintf(b, sizeof(b), "Volver");
                    break;
                default:
                    snprintf(b, sizeof(b), "Version %s", cfg::VERSION);
                    break;
            }
            put(rows[row + 1], 1, 19, b);
        }
        selected = {(uint8_t)(focus - configTop + 1), 0, 20};
    }
    else if (page == Adjust)
    {
        put(rows[0], 0, 20, adjustKind == 0 ? "AJUSTAR TEMPERATURA" : "AJUSTAR DURACION");
        snprintf(b, sizeof(b), "Valor:%02d %s", draft, adjustKind == 0 ? "C" : "h");
        put(rows[1], 0, 20, b);
        put(rows[2], 0, 20, editing ? "Pulsar: confirmar" : "Elegir Guardar/Volver");
        put(rows[3], 0, 20, "[Guardar]   [Volver]");
        selected = adjustFields[focus];
    }
    else if (page == Clock)
    {
        ClockFields shown = clockDraft;
        if (editing)
        {
            clockField(shown, focus) = draft;
            clampClockDay(shown);
        }
        put(rows[0], 0, 20, "RELOJ (24 HORAS)");
        snprintf(b, sizeof(b), "Fecha:%02d/%02d/%04d", shown.day, shown.month, shown.year);
        put(rows[1], 0, 20, b);
        snprintf(b, sizeof(b), "Hora:%02d:%02d", shown.hour, shown.minute);
        put(rows[2], 0, 20, b);
        put(rows[3], 0, 20, "[Guardar]   [Volver]");
        selected = clockFields[focus];
    }
    else
    {
        put(rows[0], 0, 20, page == StopConfirm ? "DETENER EL HORNO?" : "RECONOCER ERROR?");
        put(rows[1], 0, 20, page == StopConfirm ? "Se cancela el ciclo" :
            s.sensorOK ? "Sensor OK. Sin calor" : "Sensor sin lectura");
        put(rows[2], 0, 20, "[No]          [Si]");
        selected = confirmFields[focus];
    }
    // Indicador fijo de foco: reemplazar el separador o corchete inicial
    // sin desplazar los valores. En edicion, el bloque parpadea sobre el digito.
    int markerCol = selected.col;
    if (page == Main)
    {
        if (focus < 2)
            markerCol = selected.col - 1;  // T.Set: / H.Set:
        else if (focus == 4)
            markerCol = strlen(mainState(s)) > 10 ? 0 : 3;
    }
    else if (page == Clock && focus < 5)
        markerCol = selected.col - 1;
    else if (page == Adjust && focus == 0)
        markerCol = selected.col - 1;
    rows[selected.row][markerCol] = '>';

    writeChanges(rows);
    updateCursor(false, editing, selected.col, selected.row);
}
