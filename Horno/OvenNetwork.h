#pragma once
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
    SetTimeView
};
// Mensaje por cola: id correlaciona respuesta; issued usa millis() para rechazar ordenes viejas.
struct Command
{
    Action action;
    int value;
    uint32_t id;
    uint32_t issued;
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
};
// Respuesta de la tarea de control al bot, con estado actualizado.
struct Reply
{
    uint32_t id;
    bool ok;
    Snapshot state;
};
struct Notice
{
    char text[100];
};
void networkBegin();
bool networkRead(Command& c);
void networkReply(const Reply& r);
void networkNotice(const char* s);
void networkPortal(bool on);
bool networkConnected();
// IPv4 STA en orden de octetos a.b.c.d, o cero si no hay IP.
uint32_t networkStationIP();
bool networkAP();
bool networkBotReady();

// Control task: reserve BEFORE starting; release only after relay is physically OFF.
bool networkReserveStart();
void networkReleaseStart();
// Network task owns all ArduinoOTA calls; LCD reads only these atomics.
bool networkOTAUpdating();
unsigned networkOTAProgress();
