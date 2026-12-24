#pragma once
#include <stdint.h>  // C/C++ standard library
#include <string.h>  // C/C++ standard library

inline bool telegramSensorRestart(const char* text)
{
    return text && (!strcmp(text, "/reanudar") || !strcmp(text, "/reiniciar") ||
                    !strcmp(text, "Reanudar ciclo") || !strcmp(text, "Reiniciar ciclo"));
}

inline bool telegramSensorReset(const char* text)
{
    return text && !strcmp(text, "/reset_sensor");
}

inline bool telegramScreenReset(const char* text)
{
    return text && !strcmp(text, "/pantalla");
}

inline bool telegramResumeStopped(const char* text)
{
    // "/resumir" manda siempre; el texto suelto del boton se acepta solo fuera de un borrador.
    return text && (!strcmp(text, "/resumir") || !strcmp(text, "Resumir"));
}

// Botones de temperatura manual: Temp +1/-1 y Temp +5/-5. Devuelve el paso o 0 si no es uno.
inline int telegramTempStep(const char* text)
{
    return !text ? 0 : !strcmp(text, "Temp +1") ? 1 : !strcmp(text, "Temp -1") ? -1
           : !strcmp(text, "Temp +5") ? 5 : !strcmp(text, "Temp -5") ? -5 : 0;
}

// /debug alterna el detalle tecnico al final de los informes de estado.
inline bool telegramDebugToggle(const char* text)
{
    return text && !strcmp(text, "/debug");
}

// /b0 apaga el reporte; /b1 a /b99 indican horas enteras.
inline int telegramBeaconCommand(const char* text)
{
    if (!text || text[0] != '/' || text[1] != 'b' || text[2] < '0' || text[2] > '9')
        return -1;
    const int first = text[2] - '0';
    if (!text[3])
        return first;
    return first && text[3] >= '0' && text[3] <= '9' && !text[4]
               ? first * 10 + text[3] - '0'
               : -1;
}

class StatusBeacon
{
    uint8_t hours = 0;
    uint32_t cycle = 0, since = 0;

public:
    void configure(uint8_t value, uint32_t now)
    {
        hours = value <= 99 ? value : 0;
        since = now;
    }

    uint8_t interval() const
    {
        return hours;
    }

    // El bit inferior indica marcha; los restantes identifican el ciclo.
    // Una pausa por sensor conserva el plazo del mismo ciclo.
    void observe(uint32_t state, uint32_t now)
    {
        if ((state >> 1) != (cycle >> 1))
            since = now;
        cycle = state;
    }

    bool due(uint32_t now) const
    {
        return hours && (cycle & 1u) && now - since >= uint32_t(hours) * 3600000u;
    }

    void attempted(uint32_t now)
    {
        since = now;
    }
};

// La autorizacion nunca depende de un nombre de usuario editable.
inline bool telegramAuthorized(int64_t owner, int64_t chat, int64_t sender)
{
    return owner > 0 && chat == owner && sender == owner;
}

// No ejecutar ordenes acumuladas durante una desconexion ni con reloj invalido.
inline bool telegramFresh(int64_t now, int64_t date)
{
    return now > 1700000000LL && date > 1700000000LL &&
           now - date >= -10 && now - date <= 90;
}
