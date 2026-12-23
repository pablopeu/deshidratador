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
