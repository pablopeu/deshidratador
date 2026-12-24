#pragma once
#include "OvenNetwork.h"
#include <stdio.h>  // Biblioteca estandar C++
#include <string.h>  // Biblioteca estandar C++

// Explicacion para Telegram de un rechazo: motivo, rango o estado y como seguir.
// Devuelve false cuando conviene el texto corto rejectText(reason), que comparte el LCD.
inline bool telegramRejectDetail(Action a, int value, RejectReason reason, const Snapshot& s,
                                 char* out, size_t size)
{
    if (!out || !size)
        return false;
    out[0] = 0;
    const Phase phase = s.phase;
    const char* sense = "el control esta ocupado por otra operacion; intenta de nuevo en unos "
                        "segundos";
    const char* sensor = "el sensor todavia no esta estable: hacen falta 3 lecturas frescas <83 C "
                         "durante 2 s";
    const char* program = "en modo programa no se cambian temperatura ni horas; /manual "
                          "vuelve a manual, solo con el horno parado y sin falla";
    const char* memory = "error de memoria: revisar la NVS antes de reintentar";
    if (a == Action::ResetDisplay)
    {
        if (s.ota)
            snprintf(out, size,
                     "hay una actualizacion OTA en curso; /pantalla se admite al terminar");
        else
            snprintf(out, size,
                     "ya hay una recuperacion del LCD en curso; espera el aviso con el resultado");
        return true;
    }
    if (s.ota && a != Action::Status && a != Action::Stop)
    {
        snprintf(out, size, "hay una actualizacion OTA en curso; espera a que termine");
        return true;
    }
    if (reason == RejectReason::Tuning && a != Action::Status && a != Action::Stop)
    {
        snprintf(out, size, "hay un autotune en curso; /detener lo cancela");
        return true;
    }
    if (reason == RejectReason::Storage)
    {
        snprintf(out, size, "%s", memory);
        return true;
    }
    switch (a)
    {
        case Action::Temp:
        case Action::TempDelta:
            if (reason == RejectReason::ProgramMode)
                snprintf(out, size, "%s", program);
            else if (reason == RejectReason::Invalid)
            {
                if (a == Action::Temp)
                    snprintf(out, size,
                             "temperatura fuera de rango: usar un entero de 20 a 80 C "
                             "(actual %d C)",
                             s.temp);
                else
                    snprintf(out, size,
                             "el paso de %+d C deja la temperatura fuera de 20 a 80 C "
                             "(actual %d C)",
                             value, s.temp);
            }
            else
                return false;
            return true;
        case Action::Hours:
        case Action::HoursDelta:
            if (reason == RejectReason::ProgramMode)
                snprintf(out, size, "%s", program);
            else if (reason == RejectReason::Invalid)
            {
                if (a == Action::Hours)
                    snprintf(out, size,
                             "duracion fuera de rango: usar un entero de 1 a 99 h (actual %d h)",
                             s.hours);
                else
                    snprintf(out, size,
                             "el paso de %+d h deja la duracion fuera de 1 a 99 h (actual %d h)",
                             value, s.hours);
            }
            else
                return false;
            return true;
        case Action::Start:
            if (reason == RejectReason::Changed)
                snprintf(out, size,
                         "la biblioteca cambio o el programa no es valido: elegilo de nuevo con "
                         "/usar P01 o pasa a /manual");
            else if (reason == RejectReason::Active)
            {
                if (active(phase))
                    snprintf(out, size,
                             "ya hay un ciclo activo; para empezar uno nuevo, primero /detener");
                else if (phase == Phase::SensorFault)
                    snprintf(out, size,
                             "hay una falla de sensor pendiente; al confirmar lecturas estables "
                             "se recupera solo. /resumir retoma una parada guardada");
                else if (phase == Phase::Overheat)
                    snprintf(out, size,
                             "hay sobretemperatura enclavada; se reconoce solo con RESET local");
                else if (phase == Phase::StorageFault)
                    snprintf(out, size, "%s", memory);
                else
                    snprintf(out, size, "error de sistema; se reconoce solo con RESET local");
            }
            else if (reason == RejectReason::SensorNotReady)
                snprintf(out, size,
                         "falta una lectura fresca del sensor; intenta de nuevo en unos segundos");
            else if (reason == RejectReason::Watchdog)
                snprintf(out, size,
                         "el watchdog no esta listo; intenta de nuevo en unos segundos");
            else if (reason == RejectReason::Unavailable)
                snprintf(out, size, "%s", sense);
            else
                return false;
            return true;
        case Action::Stop:
            if (reason != RejectReason::Unavailable)
                return false;
            if (phase == Phase::Idle)
                snprintf(out, size,
                         s.stoppedCycle
                             ? "el horno ya esta parado; hay un ciclo guardado para /resumir"
                             : "el horno ya esta parado");
            else if (phase == Phase::Done)
                snprintf(out, size, "el ciclo ya termino");
            else if (fault(phase))
                snprintf(out, size,
                         "no hay un ciclo activo para detener; la falla sigue pendiente");
            else
                snprintf(out, size, "no hay un ciclo activo para detener");
            return true;
        case Action::ResumeStopped:
            if (reason == RejectReason::NoSuspendedCycle)
            {
                if (phase == Phase::SensorFault && s.sensorObserving)
                    snprintf(out, size,
                             "el ciclo esta interrumpido por el sensor: /reanudar lo retoma "
                             "cuando el sensor se estabilice");
                else if (phase == Phase::SensorFault && s.sensorRestartReady)
                    snprintf(out, size,
                             "el ciclo se interrumpio por el sensor: usa /reanudar para retomarlo");
                else
                    snprintf(out, size,
                             "no hay un ciclo detenido guardado para retomar; Detener guarda el "
                             "avance y /iniciar empieza uno nuevo");
            }
            else if (reason == RejectReason::SensorNotReady)
            {
                if (s.cooling)
                    snprintf(out, size,
                             "hay un enfriamiento en curso; espera a que termine o usa /iniciar "
                             "para un ciclo nuevo");
                else if (phase == Phase::SensorFault)
                    snprintf(out, size, "%s", sensor);
                else
                    snprintf(out, size,
                             "falta una lectura fresca del sensor; intenta de nuevo en unos "
                             "segundos");
            }
            else if (reason == RejectReason::Unavailable)
                snprintf(out, size, "%s", sense);
            else
                return false;
            return true;
        case Action::RestartSensorCycle:
            if (reason == RejectReason::SensorNotReady)
            {
                if (phase == Phase::SensorFault)
                    snprintf(out, size, "%s", sensor);
                else
                    snprintf(out, size, "no hay una falla de sensor pendiente");
            }
            else if (reason == RejectReason::NoSuspendedCycle)
            {
                if (s.stoppedCycle)
                    snprintf(out, size,
                             "la parada fue manual: usa /resumir para retomar el ciclo");
                else
                    snprintf(out, size,
                             "no hay un ciclo interrumpido guardado para retomar; si lo detuviste, "
                             "/resumir; si no, /iniciar empieza uno nuevo");
            }
            else if (reason == RejectReason::Unavailable)
                snprintf(out, size, "%s", sense);
            else
                return false;
            return true;
        case Action::ResetSensorFault:
            if (reason == RejectReason::SensorNotReady)
            {
                if (phase == Phase::SensorFault)
                    snprintf(out, size, "%s", sensor);
                else
                    snprintf(out, size, "no hay una falla de sensor pendiente para reconocer");
            }
            else if (reason == RejectReason::Unavailable)
                snprintf(out, size, "%s", sense);
            else
                return false;
            return true;
        case Action::SelectManual:
        case Action::SelectProgram:
            if (reason == RejectReason::Active)
                snprintf(out, size, "solo con el horno parado y sin falla");
            else if (reason == RejectReason::Changed)
                snprintf(out, size,
                         "la biblioteca cambio o el programa no es valido: volve a consultar con "
                         "/programas o /subprogramas");
            else if (reason == RejectReason::Unavailable)
                snprintf(out, size, "%s", sense);
            else
                return false;
            return true;
        case Action::SaveSlot:
        case Action::SaveProgram:
        case Action::RenameProgram:
        case Action::DeleteSlot:
        case Action::DeleteProgram:
            if (reason == RejectReason::Changed)
                snprintf(out, size,
                         "la biblioteca cambio: volve a consultar con /programas o /subprogramas");
            else if (reason == RejectReason::Used && a == Action::DeleteSlot)
                snprintf(out, size, "algun programa usa ese subprograma; no se puede borrar");
            else if (reason == RejectReason::Used)
                snprintf(out, size, "es el programa seleccionado; no se puede borrar");
            else if (reason == RejectReason::EmptyProgram)
                snprintf(out, size,
                         "un programa necesita al menos un paso; editalo con /programa P01 A-B");
            else if (reason == RejectReason::Invalid)
                snprintf(out, size,
                         "valores invalidos: letra A-J, temperatura 20-80 C, horas 1-99, hasta 20 "
                         "pasos, nombre de hasta 8 letras o numeros");
            else if (reason == RejectReason::Unavailable)
                snprintf(out, size, "%s", sense);
            else
                return false;
            return true;
        default:
            return false;
    }
}
