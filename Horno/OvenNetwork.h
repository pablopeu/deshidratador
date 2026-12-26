#pragma once
#include "SensorTelemetry.h"
#include <Arduino.h>  // https://github.com/espressif/arduino-esp32
#include "Oven.h"
#include "TimeDisplay.h"
// Contrato de acciones entre UI, red y tarea de control.
enum class Action : uint8_t
{
    Status,
    Start,
    Stop,
    Acknowledge,
    Temp,
    Hours,
    TempDelta,
    HoursDelta,
    PortalOn,
    PortalOff,
    SetClock,  // Solo local; value contiene minutos UTC, no afecta el contador del ciclo.
    SetTimeView,
    SaveSlot,
    DeleteSlot,
    SaveProgram,
    DeleteProgram,
    SelectProgram,
    SelectManual,
    RenameProgram,
    RestartSensorCycle,
    ResetSensorFault,
    StartAutotune,  // Solo local; value contiene objetivo 30..75 C.
    SaveControl,    // Solo local; value contiene ControlMode.
    CancelAutotune,  // Solo local; remoto usa /detener ya autorizado.
    ResetDisplay,  // Recuperacion del LCD desde el chat autorizado.
    ResumeStopped  // Retomar un ciclo guardado por PARAR.
};

// Lista positiva: ninguna accion local nueva puede entrar desde Telegram por omision.
inline bool remoteActionAllowed(Action a)
{
    return a == Action::Status || a == Action::Start || a == Action::Stop || a == Action::Temp ||
           a == Action::Hours || a == Action::TempDelta || a == Action::HoursDelta ||
           a == Action::SaveSlot || a == Action::DeleteSlot || a == Action::SaveProgram ||
           a == Action::DeleteProgram || a == Action::RenameProgram || a == Action::SelectProgram ||
           a == Action::SelectManual || a == Action::RestartSensorCycle ||
           a == Action::ResetSensorFault || a == Action::ResetDisplay || a == Action::ResumeStopped;
}

struct LocalCommand
{
    Action action = Action::Status;
    int value = 0;
    uint32_t revision = 0;
    ProgramSlot slot;
    ProgramDefinition program;
};

enum class RejectReason : uint8_t
{
    None,
    Unavailable,
    ProgramMode,
    Changed,
    Storage,
    Used,
    Invalid,
    Active,
    NeedSlot,
    StepLimit,
    EmptyProgram,
    SensorNotReady,
    NoSuspendedCycle,
    Tuning,
    NoCalibration,
    Watchdog,
    Encoder
};
inline const char* rejectText(RejectReason reason)
{
    switch (reason)
    {
        case RejectReason::None:
            return "OK";
        case RejectReason::ProgramMode:
            return "Use modo manual";
        case RejectReason::Changed:
            return "Revisar programa";
        case RejectReason::Storage:
            return "Error de memoria";
        case RejectReason::Used:
            return "En uso por programa";
        case RejectReason::Invalid:
            return "Valores invalidos";
        case RejectReason::Active:
            return "Ciclo activo/falla";
        case RejectReason::NeedSlot:
            return "Cree un subprograma";
        case RejectReason::StepLimit:
            return "Maximo 20 pasos";
        case RejectReason::EmptyProgram:
            return "Agregue un paso";
        case RejectReason::SensorNotReady:
            return "Sensor no recuperado";
        case RejectReason::NoSuspendedCycle:
            return "Sin ciclo a retomar";
        case RejectReason::Tuning:
            return "Sintonizando SSR";
        case RejectReason::NoCalibration:
            return "Falta calibracion";
        case RejectReason::Watchdog:
            return "Watchdog no listo";
        case RejectReason::Encoder:
            return "Encoder no listo";
        default:
            return "No disponible";
    }
}
// Mensaje por cola: id correlaciona respuesta; issued usa millis() para rechazar ordenes viejas.
struct Command
{
    Action action;
    int value;
    uint32_t id;
    uint32_t issued;
    LocalCommand edit{};
};
// Copia de estado, sin referencias al controlador. Puede cruzar nucleos por una cola FreeRTOS.
struct Snapshot
{
    int temp, hours;
    float actual;
    uint32_t elapsedMs;
    Phase phase;
    bool relay, sensorOK, rtcOK;
    uint32_t outageApprox;
    uint32_t rtcStamp = 0;
    bool rtcPresent = false;
    TimeView timeView = TimeView::Elapsed;
    ProgramRun program{};
    char programName[PROGRAM_NAME_LENGTH + 1]{};
    bool sensorRestartReady = false;
    bool sensorRecovered = false;
    bool sensorObserving = false;
    bool fan = false;
    bool cooling = false;
    ControlSettings control{};
    ControlSettings tuneResult{};
    TuneState tune = TuneState::None;
    uint32_t tuneTarget = 60, tuneElapsed = 0;
    unsigned tuneCycles = 0;
    TuneStability tuneStability{};
    float power = 0;
    char diagnostic[120]{};
    CycleFaults cycleFaults{};
    TuneTimeout tuneTimeout = TuneTimeout::None;
    float tuneRise = 0;
    SensorRomState sensorRom = SensorRomState::Missing;
    SensorReport sensorReport{};
    bool stoppedCycle = false;
    bool ota = false;  // Actualizacion OTA en curso al armar la respuesta.
    uint32_t preheatMs = 0;  // Tiempo en Preheat sin contar el ciclo.
    uint32_t lcdErrors = 0, lcdRecoveries = 0;  // Diagnostico del bus del LCD desde el arranque.
};
// Respuesta de la tarea de control al bot, con estado actualizado.
struct Reply
{
    uint32_t id;
    bool ok;
    Snapshot state;
    RejectReason reason = RejectReason::None;
    ProgramLibrary library{};
};
struct Notice
{
    char text[160];
};
void networkBegin();
bool networkRead(Command& c);
void networkReply(const Reply& r);
void networkNotice(const char* s);
void networkCycleStatus(uint32_t serial, bool active);
void networkPortal(bool on);
bool networkConnected();
// IPv4 STA en orden de octetos a.b.c.d, o cero si no hay IP.
uint32_t networkStationIP();
bool networkAP();
bool networkBotReady();

// Informes con el detalle tecnico (/debug): decide si un episodio de sensor sin ciclo se avisa.
bool networkDebugReports();
// Reservar antes de iniciar; liberar tras ciclo/cooldown y ambas salidas OFF.
bool networkReserveStart();
void networkReleaseStart();
// Network task owns all ArduinoOTA calls; LCD reads only these atomics.
bool networkOTAUpdating();
unsigned networkOTAProgress();
