#include "../TelegramReject.h"
#include <cassert>
#include <cstdio>
#include <cstring>

static bool detail(Action a, int value, RejectReason reason, const Snapshot& s, char* out,
                   size_t size)
{
    return telegramRejectDetail(a, value, reason, s, out, size);
}

int main()
{
    char text[240];
    Snapshot s{};
    s.temp = 60;
    s.hours = 8;
    // Rangos de ajustes manuales con el valor actual.
    assert(detail(Action::Temp, 90, RejectReason::Invalid, s, text, sizeof(text)) &&
           strstr(text, "20 a 80") && strstr(text, "60 C"));
    assert(detail(Action::TempDelta, 5, RejectReason::Invalid, s, text, sizeof(text)) &&
           strstr(text, "+5") && strstr(text, "20 a 80"));
    assert(detail(Action::Hours, 0, RejectReason::Invalid, s, text, sizeof(text)) &&
           strstr(text, "1 a 99") && strstr(text, "8 h"));
    assert(detail(Action::HoursDelta, -1, RejectReason::Invalid, s, text, sizeof(text)) &&
           strstr(text, "-1") && strstr(text, "1 a 99"));
    assert(detail(Action::Temp, 90, RejectReason::ProgramMode, s, text, sizeof(text)) &&
           strstr(text, "/manual") && strstr(text, "programa"));
    assert(detail(Action::HoursDelta, 1, RejectReason::ProgramMode, s, text, sizeof(text)) &&
           strstr(text, "/manual"));
    // Inicio rechazado: cada motivo y estado dice que falta y como seguir.
    s.phase = Phase::Running;
    assert(detail(Action::Start, 0, RejectReason::Active, s, text, sizeof(text)) &&
           strstr(text, "/detener"));
    s.phase = Phase::SensorFault;
    assert(detail(Action::Start, 0, RejectReason::Active, s, text, sizeof(text)) &&
           strstr(text, "/reanudar") && strstr(text, "/resumir") && strstr(text, "/reset_sensor"));
    s.phase = Phase::Overheat;
    assert(detail(Action::Start, 0, RejectReason::Active, s, text, sizeof(text)) &&
           strstr(text, "RESET local"));
    s.phase = Phase::SystemFault;
    assert(detail(Action::Start, 0, RejectReason::Active, s, text, sizeof(text)) &&
           strstr(text, "RESET local"));
    s.phase = Phase::Idle;
    assert(detail(Action::Start, 0, RejectReason::SensorNotReady, s, text, sizeof(text)) &&
           strstr(text, "lectura fresca"));
    assert(detail(Action::Start, 0, RejectReason::Changed, s, text, sizeof(text)) &&
           strstr(text, "/usar") && strstr(text, "/manual"));
    assert(detail(Action::Start, 0, RejectReason::Watchdog, s, text, sizeof(text)) &&
           strstr(text, "watchdog"));
    // Detener sin ciclo activo.
    assert(detail(Action::Stop, 0, RejectReason::Unavailable, s, text, sizeof(text)) &&
           strstr(text, "ya esta parado") && !strstr(text, "/resumir"));
    s.stoppedCycle = true;
    assert(detail(Action::Stop, 0, RejectReason::Unavailable, s, text, sizeof(text)) &&
           strstr(text, "/resumir"));
    s.stoppedCycle = false;
    s.phase = Phase::Done;
    assert(detail(Action::Stop, 0, RejectReason::Unavailable, s, text, sizeof(text)) &&
           strstr(text, "ya termino"));
    // Resumir, reanudar por sensor y reset_sensor.
    s.phase = Phase::Idle;
    assert(detail(Action::ResumeStopped, 0, RejectReason::NoSuspendedCycle, s, text,
                  sizeof(text)) &&
           strstr(text, "Detener guarda") && strstr(text, "/iniciar"));
    s.cooling = true;
    assert(detail(Action::ResumeStopped, 0, RejectReason::SensorNotReady, s, text, sizeof(text)) &&
           strstr(text, "enfriamiento"));
    s.cooling = false;
    s.phase = Phase::SensorFault;
    assert(detail(Action::ResumeStopped, 0, RejectReason::SensorNotReady, s, text, sizeof(text)) &&
           strstr(text, "3 lecturas frescas"));
    assert(detail(Action::RestartSensorCycle, 0, RejectReason::SensorNotReady, s, text,
                  sizeof(text)) &&
           strstr(text, "3 lecturas frescas"));
    assert(detail(Action::ResetSensorFault, 0, RejectReason::SensorNotReady, s, text,
                  sizeof(text)) &&
           strstr(text, "3 lecturas frescas"));
    s.sensorRestartReady = true;
    assert(detail(Action::ResumeStopped, 0, RejectReason::NoSuspendedCycle, s, text,
                  sizeof(text)) &&
           strstr(text, "/reanudar"));
    s.phase = Phase::Idle;
    assert(detail(Action::RestartSensorCycle, 0, RejectReason::NoSuspendedCycle, s, text,
                  sizeof(text)) &&
           strstr(text, "/resumir") && strstr(text, "/iniciar"));
    s.stoppedCycle = true;
    assert(detail(Action::RestartSensorCycle, 0, RejectReason::NoSuspendedCycle, s, text,
                  sizeof(text)) &&
           strstr(text, "/resumir") && !strstr(text, "/iniciar"));
    s.stoppedCycle = false;
    assert(detail(Action::ResetSensorFault, 0, RejectReason::SensorNotReady, s, text,
                  sizeof(text)) &&
           strstr(text, "no hay una falla de sensor pendiente"));
    // Pantalla y actualizacion OTA.
    assert(detail(Action::ResetDisplay, 0, RejectReason::Unavailable, s, text, sizeof(text)) &&
           strstr(text, "recuperacion del LCD en curso"));
    s.ota = true;
    assert(detail(Action::Start, 0, RejectReason::Unavailable, s, text, sizeof(text)) &&
           strstr(text, "OTA en curso"));
    assert(detail(Action::Temp, 90, RejectReason::Invalid, s, text, sizeof(text)) &&
           strstr(text, "OTA en curso"));
    assert(detail(Action::ResetDisplay, 0, RejectReason::Unavailable, s, text, sizeof(text)) &&
           strstr(text, "OTA en curso") && strstr(text, "/pantalla"));
    assert(detail(Action::Stop, 0, RejectReason::Unavailable, s, text, sizeof(text)) &&
           strstr(text, "ya esta parado"));  // Detener se admite durante OTA.
    s.ota = false;
    // Autotune, biblioteca y memoria.
    assert(detail(Action::SelectProgram, 0, RejectReason::Tuning, s, text, sizeof(text)) &&
           strstr(text, "autotune") && strstr(text, "/detener"));
    assert(detail(Action::SelectProgram, 0, RejectReason::Active, s, text, sizeof(text)) &&
           strstr(text, "parado y sin falla"));
    assert(detail(Action::SelectManual, 0, RejectReason::Active, s, text, sizeof(text)) &&
           strstr(text, "parado y sin falla"));
    assert(detail(Action::DeleteSlot, 0, RejectReason::Used, s, text, sizeof(text)) &&
           strstr(text, "algun programa usa"));
    assert(detail(Action::DeleteProgram, 0, RejectReason::Used, s, text, sizeof(text)) &&
           strstr(text, "programa seleccionado"));
    assert(detail(Action::SaveProgram, 0, RejectReason::EmptyProgram, s, text, sizeof(text)) &&
           strstr(text, "/programa P01 A-B"));
    assert(detail(Action::SaveSlot, 0, RejectReason::Invalid, s, text, sizeof(text)) &&
           strstr(text, "20-80") && strstr(text, "1-99"));
    assert(detail(Action::SaveProgram, 0, RejectReason::Changed, s, text, sizeof(text)) &&
           strstr(text, "/programas"));
    assert(detail(Action::Start, 0, RejectReason::Storage, s, text, sizeof(text)) &&
           strstr(text, "memoria"));
    // Sin detalle especifico: el llamador usa rejectText(reason), que comparte el LCD.
    assert(!detail(Action::StartAutotune, 0, RejectReason::Active, s, text, sizeof(text)));
    assert(!detail(Action::SaveControl, 0, RejectReason::NoCalibration, s, text, sizeof(text)));
    assert(!detail(Action::Start, 0, RejectReason::None, s, text, sizeof(text)));
    assert(!telegramRejectDetail(Action::Temp, 90, RejectReason::Invalid, s, nullptr, 0));
    // Un buffer chico trunca sin desbordar.
    char tiny[12];
    assert(detail(Action::Temp, 90, RejectReason::Invalid, s, tiny, sizeof(tiny)));
    assert(memchr(tiny, 0, sizeof(tiny)) != nullptr);
    puts("PASS Telegram rejection details state range, cause and next step");
    return 0;
}
