// Horno de deshidratacion ESP32 - v2.0.16

#include <Arduino.h>  // https://github.com/espressif/arduino-esp32
#include <Wire.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/Wire
#include <OneWire.h>  // https://github.com/PaulStoffregen/OneWire
#include <DallasTemperature.h>  // https://github.com/milesburton/Arduino-Temperature-Control-Library
#include <RTClib.h>  // https://github.com/adafruit/RTClib
#include <Preferences.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/Preferences
#include <esp_task_wdt.h>  // https://github.com/espressif/esp-idf
#include <esp_system.h>  // https://github.com/espressif/esp-idf
#include <stdlib.h>  // C/C++ standard library (no Arduino library to install)
#include <sys/time.h>  // C/C++ standard library (no Arduino library to install)
#include <time.h>  // C/C++ standard library (no Arduino library to install)
#include "Config.h"
#include "Version.h"
#include "RunStorage.h"
#include "ProgramEdits.h"
#include "RtcClock.h"
#include "Oven.h"
#include "Outputs.h"
#include "FaultDiagnostics.h"
#include "ControlStorage.h"
#include "ControlActions.h"
#include "Display.h"
#include "LcdRecovery.h"
#include "Input.h"
#include "SensorRestart.h"
#include "OvenNetwork.h"

// Instancias de hardware y controlador. Solo setup()/loop() modifican Oven.
Oven oven;
Display display;
LcdRecovery lcdRecovery;
bool lcdReportPending = false;
RTC_DS3231 rtc;
Preferences storage;
Preferences programStorage;
ProgramLibrary library;
RejectReason commandReject = RejectReason::Unavailable;
OneWire ow(cfg::ONE_WIRE);
DallasTemperature ds(&ow);
SensorReader sensorReader;
SensorTelemetry sensorTelemetry;
SensorRomState sensorRom = SensorRomState::Missing;
// Indicadores de salud; distinguir RTC ausente, hora invalida, NVS y watchdog.
bool rtcPresent = false, rtcOK = false, storageOK = false, watchdogOK = false, conversion = false;
bool rtcManual = false, inputOK = false;
FaultCause faultCause = FaultCause::None;
int bootReason = 0;
TimeView timeView = TimeView::Elapsed;
// Marcas de tiempo monotono en ms, excepto lastStamp/outageApprox (segundos RTC).
uint32_t conversionStart = 0, lastRequest = 0, lastSave = 0, lastRTC = 0, lastStamp = 0,
         outageApprox = 0;
Phase announced = Phase::Idle;
uint32_t announcedStep = 0, announcedSerial = 0;
SensorRecoveryNotice sensorRecoveryNotice;
IdleFaultNotice idleFaultNotice;
Outputs physical;
bool announcedCooling = false;
TuneState announcedTune = TuneState::None;

// Diagnostico de la tarea de entradas: la cola publica una copia de sus contadores.
uint32_t debugLast = 0;
InputStats debugStats{};

void debugReport(uint32_t now)
{
    if (!cfg::SERIAL_VERBOSE || now - debugLast < 2000)
        return;

    debugLast = now;
    inputStats(debugStats);
    Serial.printf(
        "[UI] A=%d B=%d SW=%d | derecha=%lu izquierda=%lu taps=%lu perdidos=%lu | pausa_max=%lu "
        "us\n",
        debugStats.a, debugStats.b, debugStats.sw, (unsigned long)debugStats.right,
        (unsigned long)debugStats.left, (unsigned long)debugStats.taps,
        (unsigned long)debugStats.dropped, (unsigned long)debugStats.maxGapUs);
    Serial.printf("[ESTADO] %s sensorOK=%d RTC=%d NVS=%d WDT=%d WiFi=%d\n", phaseName(oven.phase),
                  oven.sensorOK, rtcOK, storageOK, watchdogOK, networkConnected());
    Serial.printf(
        "[CICLO] T=%d H=%d transcurrido=%lu ms restante=%lu ms rele=%d\n", oven.temp, oven.hours,
        (unsigned long)oven.elapsedMs,
        (unsigned long)(oven.elapsedMs < oven.duration() ? oven.duration() - oven.elapsedMs : 0),
        physical.heater);
    Serial.printf("[VENTILACION] rele=%d cooldown=%d\n", physical.fan,
                  oven.ventilation.cooling());
    Serial.printf("[CONTROL] %s potencia=%.1f%% tune=%s\n", controlName(oven.control.mode),
                  oven.control.enabled() && !oven.tune.running()
                      ? oven.regulator.percent() : oven.relay ? 100.0 : 0.0,
                  tuneName(oven.tune.state));
}

uint32_t clockStamp()
{
    if (rtcOK)
        return lastStamp;
    const time_t systemStamp = time(nullptr);
    return systemStamp >= CLOCK_MIN_STAMP && systemStamp < CLOCK_MAX_STAMP
               ? static_cast<uint32_t>(systemStamp) : 0;
}

// Unico punto de conmutacion durante el funcionamiento. La demanda logica no basta: NVS, watchdog
// y sensor deben estar sanos.
void applyOutputs()
{
    const uint32_t now = millis();
    const bool paused = oven.sensorObserving();
    sensorTelemetry.observePause(paused, now, paused && !sensorTelemetry.isPaused() ? clockStamp() : 0,
                                 oven.sensorFaultIssue);
    driveOutputs(requestedOutputs(oven, now, storageOK, watchdogOK, networkOTAUpdating()),
                 physical,
                 [](bool on)
                 {
                     digitalWrite(cfg::HEATER_SSR, on != cfg::HEATER_ACTIVE_LOW ? HIGH : LOW);
                     sensorTelemetry.edge(on ? SensorEdge::HeaterOn : SensorEdge::HeaterOff, millis());
                     Serial.printf("[SSR] %s real=%.2f C objetivo=%d C\n", on ? "ON" : "OFF",
                                   oven.actual, oven.temp);
                 },
                 [](bool on)
                 {
                     digitalWrite(cfg::FAN_RELAY, on != cfg::FAN_ACTIVE_LOW ? HIGH : LOW);
                     sensorTelemetry.edge(on ? SensorEdge::FanOn : SensorEdge::FanOff, millis());
                     Serial.printf("[VENTILADOR] %s\n", on ? "ON" : "OFF");
                 });
    lcdRecovery.observe(millis(), active(oven.phase) || oven.tune.running(),
                        physical.fan, physical.heater);
}

// Copia del estado para LCD y cola de respuestas. No se comparte Oven entre nucleos.
Snapshot snapshot()
{
    Snapshot state{oven.temp,     oven.hours,    oven.actual, oven.elapsedMs, oven.phase,
                   physical.heater, oven.sensorOK, rtcOK,     outageApprox,   clockStamp(),
                   rtcPresent,    timeView,      oven.program};
    if (oven.program.combined())
        memcpy(state.programName, library.programs[oven.program.selected].name,
               sizeof(state.programName));
    const uint32_t now = millis();
    state.sensorObserving = oven.sensorObserving();
    state.sensorRecovered = oven.sensorRestartReady(now);
    state.sensorRestartReady = state.sensorRecovered && active(oven.suspendedPhase);
    if (fault(oven.phase))
        describeFault(state.diagnostic, sizeof(state.diagnostic), oven.phase, faultCause,
                      bootReason, oven.fresh(now), oven.actual, oven.sensorFaultIssue, oven.overheatAt);
    state.fan = physical.fan;
    state.cooling = oven.ventilation.cooling();
    state.control = oven.control;
    state.tuneResult = oven.tune.result;
    state.tune = oven.tune.state;
    state.tuneTarget = oven.tune.target;
    state.tuneElapsed = oven.tune.elapsed(now);
    state.tuneCycles = oven.tune.cycles;
    state.tuneStability = oven.tune.stability;
    state.tuneTimeout = oven.tune.timeout;
    state.tuneRise = oven.tune.temperatureRise();
    state.cycleFaults = oven.cycleFaults;
    state.sensorRom = sensorRom;
    state.sensorReport = sensorTelemetry.snapshot();
    state.stoppedCycle = active(oven.stoppedPhase);
    state.ota = networkOTAUpdating();
    state.preheatMs = oven.preheatElapsed(now);
    state.lcdErrors = display.busErrors();
    state.lcdRecoveries = display.recoveries();
    state.power = oven.control.enabled() && !oven.tune.running()
                      ? oven.regulator.percent() : physical.heater ? 100 : 0;
    return state;
}

// Consultar el RTC una vez por segundo. Sincronizar con la hora del sistema cuando es valida; el
// RTC no mide el tiempo efectivo del ciclo.
void rtcService(uint32_t now)
{
    if (!rtcPresent || now - lastRTC < 1000)
        return;
    lastRTC = now;
    DateTime d = rtc.now();
    rtcOK = !rtc.lostPower() && d.isValid() && validClockStamp(d.unixtime());
    if (rtcOK)
        lastStamp = d.unixtime();
    else
        lastStamp = 0;
    // Si NTP corrige el reloj del sistema, actualizar tambien el DS3231.
    time_t sys = time(nullptr);
    if (clockNeedsSync(rtcManual, rtcOK, lastStamp, sys))
    {
        rtc.adjust(DateTime((uint32_t)sys));
        lastStamp = (uint32_t)sys;
        rtcOK = true;
    }
}

// Ajuste local verificado, independiente de Oven y de su contador monotono.
bool setClock(int utcMinutes)
{
    if (!rtcPresent || !storageOK || !validClockMinutes(utcMinutes))
        return false;
    // Recordar el ajuste manual para que NTP no lo deshaga al segundo siguiente.
    // NTP sigue funcionando en el reloj de sistema usado por TLS/Telegram.
    if (storage.putBool("rtc-manual", true) != 1 || !storage.getBool("rtc-manual", false))
    {
        Serial.println("[RTC] ERROR: no se pudo guardar el modo manual");
        return false;
    }
    rtcManual = true;
    const uint32_t stamp = (uint32_t)utcMinutes * 60u;
    rtc.adjust(DateTime(stamp));
    const DateTime check = rtc.now();
    rtcOK = !rtc.lostPower() && check.isValid() && validClockStamp(check.unixtime()) &&
            check.unixtime() >= stamp && check.unixtime() - stamp <= 1;
    lastStamp = rtcOK ? check.unixtime() : 0;
    lastRTC = millis();
    const time_t systemStamp = time(nullptr);
    if (rtcOK && (systemStamp < CLOCK_MIN_STAMP || systemStamp >= CLOCK_MAX_STAMP))
    {
        const timeval tv{(time_t)lastStamp, 0};
        settimeofday(&tv, nullptr);
    }
    Serial.printf("[RTC] Ajuste manual %s UTC=%lu\n", rtcOK ? "OK" : "ERROR",
                  (unsigned long)lastStamp);
    return rtcOK;
}

// Guardar el registro completo con checksum. Si falla la escritura, inhibir la salida y registrar
// falla logica.
bool persist(uint32_t now)
{
    if (!storageOK)
        return false;
    if (!writeRun(storage, runRecord(oven, lastStamp)))
    {
        Serial.println("[NVS] ERROR: escritura o lectura de verificacion fallida");
        storageOK = false;
        faultCause = FaultCause::RunWrite;
        oven.fail(Phase::StorageFault, now);
        applyOutputs();
        return false;
    }
    oven.dirty = false;
    oven.stepPending = false;
    lastSave = now;
    if (cfg::SERIAL_VERBOSE)
        Serial.printf("[NVS] Guardado %s T=%d H=%d transcurrido=%lu ms\n", phaseName(oven.phase),
                      oven.temp, oven.hours, (unsigned long)oven.elapsedMs);
    return true;
}

// Conciliar estado logico, persistencia, salida fisica y bloqueo OTA. Orden critico: primero
// apagar, luego persistir, luego permitir ON.
void reconcile(uint32_t now)
{  // OFF immediately; ON only after durable transition.
    if (oven.tune.running() && (!storageOK || !watchdogOK || networkOTAUpdating()))
    {
        if (storageOK)
            faultCause = watchdogOK ? FaultCause::TuneInterlock : FaultCause::Watchdog;
        oven.fail(!storageOK ? Phase::StorageFault : Phase::SystemFault, now);
    }
    if (!oven.relay)
        applyOutputs();
    if (oven.dirty || (active(oven.phase) && now - lastSave >= cfg::SAVE_MS))
        persist(now);
    if (!networkOTAUpdating() && oven.sensorObserving())
    {
        const auto result = recoverSensorAutomatically(
            oven, now, storageOK && watchdogOK,
            []() { return networkReserveStart(); }, [now]() { return persist(now); });
        if (result == SensorRestartResult::Started)
        {
            announced = oven.phase;
            announcedStep = oven.program.index;
            announcedSerial = oven.program.serial;
            Serial.println("Sensor recuperado automaticamente. Ciclo retomado.");
        }
    }
    else if (!networkOTAUpdating() && oven.phase == Phase::SensorFault && !oven.sensorObserving())
    {
        // Sin ciclo suspendido (parado, finalizado o cooldown): vuelve solo a PARADO.
        // No habilita calor: solo exige que no haya OTA, para no esperar el fin del enfriamiento.
        const auto result = recoverIdleSensorAutomatically(
            oven, now, storageOK && watchdogOK,
            []() { return !networkOTAUpdating(); }, [now]() { return persist(now); });
        if (result == SensorRestartResult::Reset)
        {
            announced = oven.phase;
            announcedStep = oven.program.index;
            announcedSerial = oven.program.serial;
            Serial.println("Sensor recuperado automaticamente. El horno vuelve a PARADO.");
            // Sin /debug solo se avisa la recuperacion si la falla llego a avisarse.
            if (idleFaultNotice.leave() || networkDebugReports())
            {
                const char* notice =
                    active(oven.stoppedPhase)
                        ? "Sensor recuperado automaticamente. El horno vuelve a PARADO; "
                          "/resumir retoma el ciclo detenido."
                        : "Sensor recuperado automaticamente. El horno vuelve a PARADO; "
                          "/iniciar arranca un ciclo nuevo.";
                networkNotice(notice);
            }
        }
    }
    // Cualquier otra salida de SensorFault (RESET local o remoto) cierra el aviso de falla ociosa.
    if (oven.phase != Phase::SensorFault)
        idleFaultNotice.leave();
    applyOutputs();
    networkCycleStatus(oven.program.serial, active(oven.phase));
    if (mayReleaseControl(oven, physical))
        networkReleaseStart();
    if (announcedTune != oven.tune.state)
    {
        announcedTune = oven.tune.state;
        char notice[sizeof(Notice::text)];
        if (announcedTune == TuneState::Unstable)
        {
            char detail[100];
            describeTuneInstability(detail, sizeof(detail), oven.tune.stability);
            snprintf(notice, sizeof(notice), "Autotune a %lu C: %s. %s",
                     (unsigned long)oven.tune.target, tuneName(announcedTune), detail);
        }
        else
        {
            char detail[80];
            describeTuneStop(detail, sizeof(detail), announcedTune, oven.tune.timeout,
                             oven.tune.temperatureRise(), oven.tune.target);
            if (announcedTune == TuneState::Sensor && oven.phase == Phase::SensorFault)
                snprintf(detail, sizeof(detail), "Sensor: %s.", sensorIssueText(oven.sensorFaultIssue));
            snprintf(notice, sizeof(notice), "Autotune: %s. %s", tuneName(announcedTune),
                     detail[0] ? detail : announcedTune == TuneState::Ready
                         ? "Revise y GUARDE en CFG > PID-Autotune; no inicia ciclo."
                         : "Consulte CFG > PID-Autotune; /detener cancela.");
        }
        networkNotice(notice);
        Serial.println(notice);
    }
    if (announcedCooling != oven.ventilation.cooling())
    {
        announcedCooling = oven.ventilation.cooling();
        const char* notice = announcedCooling
            ? "Enfriando: resistencia OFF; ventilador hasta 35 C estables por 30 s o maximo 20 min."
            : oven.ventilation.end == Ventilation::End::Temperature
                ? "Enfriamiento terminado por temperatura. Ventilador OFF."
                : oven.ventilation.end == Ventilation::End::Timeout
                    ? "Enfriamiento: limite de 20 min alcanzado. Ventilador OFF; no confirma temperatura."
                    : active(oven.phase)
                        ? "Nuevo ciclo explicito: termina el enfriamiento y mantiene ventilacion."
                        : fault(oven.phase) ? "Enfriamiento cancelado por falla. Salidas OFF."
                                           : "Enfriamiento cancelado. Salidas OFF.";
        if (announcedCooling)
        {
            networkNotice(notice);
            Serial.println(notice);
        }
        else
        {
            char measurement[30], message[sizeof(Notice::text)];
            if (oven.fresh(now))
                snprintf(measurement, sizeof(measurement), "%.1f C", oven.actual);
            else
                snprintf(measurement, sizeof(measurement), "sin lectura fresca");
            const unsigned long seconds = oven.ventilation.elapsed(now) / 1000u;
            snprintf(message, sizeof(message), "%s Duracion %lu:%02lu; %s.", notice,
                     seconds / 60, seconds % 60, measurement);
            networkNotice(message);
            Serial.println(message);
        }
    }
    // Notificar solo transiciones, no en cada vuelta del loop.
    if (!oven.sensorObserving() &&
        (announced != oven.phase ||
         (oven.program.combined() &&
          (announcedStep != oven.program.index || announcedSerial != oven.program.serial))))
    {
        announced = oven.phase;
        announcedStep = oven.program.index;
        announcedSerial = oven.program.serial;
        char b[sizeof(Notice::text)];
        if (fault(announced))
            describeFault(b, sizeof(b), announced, faultCause, bootReason,
                          oven.fresh(now), oven.actual, oven.sensorFaultIssue, oven.overheatAt);
        else if (oven.program.combined())
            snprintf(b, sizeof(b), "P%02ld paso %lu/%lu %c: %s", (long)oven.program.selected + 1,
                     (unsigned long)oven.program.index + 1, (unsigned long)oven.program.count,
                     'A' + (int)oven.program.steps[oven.program.index].slot,
                     oven.phase == Phase::Preheat ? "ESPERA TEMPERATURA" : phaseName(announced));
        else
            snprintf(b, sizeof(b), "Horno: %s", phaseName(announced));
        if (oven.phase == Phase::SensorFault)
            Serial.println(b);  // Sin ciclo: avisa abajo solo si persiste o con /debug.
        else
        {
            networkNotice(b);
            Serial.println(b);
        }
    }
    // Falla de sensor sin ciclo suspendido: se recupera sola y no cambia nada para el usuario.
    // Con /debug se informa al entrar; sin /debug solo si pasa un minuto sin recuperarse,
    // y en ese caso tambien se informa cuando vuelve.
    if (oven.phase == Phase::SensorFault && !oven.sensorObserving())
    {
        if (!idleFaultNotice.active())
            idleFaultNotice.enter(now);
        if (idleFaultNotice.due(now, networkDebugReports()))
        {
            char b[sizeof(Notice::text)];
            describeFault(b, sizeof(b), oven.phase, faultCause, bootReason, oven.fresh(now),
                          oven.actual, oven.sensorFaultIssue, oven.overheatAt);
            snprintf(b + strlen(b), sizeof(b) - strlen(b),
                     " Sin ciclo activo; /iniciar no disponible hasta que responda.");
            networkNotice(b);
            Serial.println(b);
        }
    }
    if (networkDebugReports() && sensorRecoveryNotice.poll(oven, now))
    {
        const char* b = active(oven.stoppedPhase)
                            ? "Sensor recuperado. El horno vuelve a PARADO automaticamente; "
                              "/resumir retoma el ciclo detenido."
                            : "Sensor recuperado. El horno vuelve a PARADO automaticamente; "
                              "/iniciar arranca un ciclo nuevo.";
        networkNotice(b);
        Serial.println(b);
    }
}

// Seleccionar la ROM con las salidas apagadas. Si no responde al arrancar,
// la última ROM válida permite esperar a esa misma sonda sin redescubrirla.
void configureSensor()
{
    constexpr char key[] = "sensor-rom";
    DeviceAddress saved{}, found{}, verified{};
    const bool haveSaved = storageOK && storage.isKey(key) &&
                           storage.getBytes(key, saved, sizeof(saved)) == sizeof(saved) &&
                           ds.validAddress(saved) && ds.validFamily(saved);
    ds.begin();
    if (!ds.getAddress(found, 0))
    {
        if (haveSaved)
        {
            sensorReader.bind(saved);
            sensorRom = SensorRomState::Saved;
        }
        return;
    }
    sensorReader.bind(found);
    ds.setResolution(found, 12);
    if (haveSaved && !memcmp(saved, found, sizeof(found)))
    {
        sensorRom = SensorRomState::Same;
        return;
    }
    sensorRom = haveSaved ? SensorRomState::Changed : SensorRomState::First;
    if (!storageOK || storage.putBytes(key, found, sizeof(found)) != sizeof(found) ||
        storage.getBytes(key, verified, sizeof(verified)) != sizeof(verified) ||
        memcmp(found, verified, sizeof(found)))
    {
        Serial.println("[DS] No se pudo guardar y verificar la ROM para el próximo arranque.");
        if (!haveSaved)
            sensorRom = SensorRomState::Unverified;
    }
}

// Una sola conversión por segundo. La relectura por CRC usa la misma conversión.
SensorReading readTemperature(const uint8_t* address)
{
    if (millis() - conversionStart > cfg::SENSOR_TIMEOUT_MS)
        return {NAN, SensorIssue::Expired};
    if (address[0] != DS18B20MODEL)
    {
        const float value = ds.getTempC(address);
        return {value, value == DEVICE_DISCONNECTED_C ? SensorIssue::Unknown : SensorIssue::None};
    }
    return readDs18b20(ow, address);
}

void recordSensorReading(SensorReading reading, uint32_t now)
{
    if (oven.sensorOK && !oven.fresh(now))
        reading = {NAN, SensorIssue::Expired};
    if (cfg::SERIAL_VERBOSE)
        Serial.printf("[DS] t=%.2f C\n", reading.temperature);
    if (active(oven.phase) || oven.sensorObserving())
        sensorTelemetry.attempt(now, reading);
    const Phase previous = oven.phase;
    oven.sample(reading.temperature, now, reading.issue);
    if (!oven.relay)
        applyOutputs();
    if (oven.phase != previous && fault(oven.phase))
        Serial.printf("[FALLA NUEVA] %s, lectura=%.2f C\n", phaseName(oven.phase),
                      reading.temperature);
}

void sensorService(uint32_t now)
{
    if (conversion && now - conversionStart >= cfg::SENSOR_CONVERSION_MS)
    {
        conversion = false;
        const auto reading = sensorReader.read(readTemperature);
        const uint32_t readAt = millis();
        recordSensorReading(readAt - conversionStart > cfg::SENSOR_TIMEOUT_MS
                                ? SensorReading{NAN, SensorIssue::Expired} : reading, readAt);
    }

    if (!conversion && now - lastRequest >= cfg::SENSOR_PERIOD_MS)
    {
        lastRequest = now;
        const uint8_t* address = sensorReader.rom();
        if (!address)
            recordSensorReading({NAN, SensorIssue::Address}, millis());
        else if (!requestSensorConversion(ow, address, ds.isParasitePowerMode()))
            recordSensorReading({NAN, SensorIssue::ConversionPresence}, millis());
        else
        {
            conversionStart = millis();
            conversion = true;
        }
    }
}

// La biblioteca se cambia en una sola escritura verificada, sin tocar el ciclo activo.
bool modifyLibrary(const LocalCommand& c, uint32_t now)
{
    commandReject = RejectReason::Invalid;
    if (!storageOK)
        return false;
    ProgramLibrary candidate;
    if (!prepareLibraryEdit(c, library, oven.program.selected, candidate, commandReject))
        return false;
    if (!writeLibrary(programStorage, candidate))
    {
        storageOK = false;
        oven.fail(Phase::StorageFault, now);
        applyOutputs();
        commandReject = RejectReason::Storage;
        faultCause = FaultCause::LibraryWrite;
        Serial.println("[NVS] ERROR al guardar biblioteca");
        return false;
    }
    library = candidate;
    return true;
}

// Entrada comun para las acciones locales y remotas. Se validan contra el mismo controlador y se
// persiste cualquier cambio.
bool execute(Action a, int v, const LocalCommand* local = nullptr)
{
    uint32_t now = millis();
    if (a != Action::ResetDisplay)
        oven.tick(now);
    bool ok = false;
    commandReject = RejectReason::Unavailable;
    if (networkOTAUpdating() && a != Action::Status && a != Action::Stop)
    {
        reconcile(now);
        return false;
    }
    if (oven.tune.running() && a != Action::Status && a != Action::Stop &&
        a != Action::CancelAutotune && a != Action::ResetDisplay)
    {
        commandReject = RejectReason::Tuning;
        reconcile(now);
        return false;
    }
    switch (a)
    {
        case Action::ResetDisplay:
            if (lcdReportPending)
                return false;
            display.requestRecovery();
            lcdReportPending = true;
            commandReject = RejectReason::None;
            return true;
        case Action::Status:
            ok = true;
            break;
        // Reservar el bloqueo antes de iniciar para excluir una transferencia OTA concurrente.
        // Cada rechazo informa que falta, para que el bot explique rango o condicion.
        case Action::Start:
            if (!oven.selectionCurrent(library))
            {
                commandReject = RejectReason::Changed;
                break;
            }
            if (!storageOK)
            {
                commandReject = RejectReason::Storage;
                break;
            }
            if (!watchdogOK)
            {
                commandReject = RejectReason::Watchdog;
                break;
            }
            if (active(oven.phase) || fault(oven.phase))
            {
                commandReject = RejectReason::Active;
                break;
            }
            if (!oven.fresh(now))
            {
                commandReject = RejectReason::SensorNotReady;
                break;
            }
            // Durante cooldown Control conserva la reserva, sin liberarla ni competir con OTA.
            ok = (oven.ventilation.cooling() || networkReserveStart()) && oven.start(now);
            if (ok)
                sensorTelemetry.startCycle();
            break;
        case Action::Stop:
            ok = oven.stop(now);
            break;
        case Action::StartAutotune:
        {
            const auto result = local
                ? startControlTune(oven, now, v, storageOK && watchdogOK,
                                   []() { return networkReserveStart(); })
                : ControlResult::Active;
            ok = result == ControlResult::Started;
            commandReject = result == ControlResult::SensorNotReady ? RejectReason::SensorNotReady
                                                                    : RejectReason::Active;
            break;
        }
        case Action::CancelAutotune:
            ok = local && !active(oven.phase) &&
                 (oven.tune.running() || oven.ventilation.cooling()) && oven.stop(now);
            commandReject = RejectReason::Active;
            break;
        case Action::SaveControl:
        {
            const auto result = local
                ? saveController(oven, now, v, storageOK && watchdogOK,
                                 []() { return networkReserveStart(); },
                                 [](const ControlSettings& value) { return writeControl(storage, value); })
                : ControlResult::Active;
            ok = result == ControlResult::Saved;
            commandReject = result == ControlResult::NoCalibration ? RejectReason::NoCalibration
                            : result == ControlResult::StorageFailed ? RejectReason::Storage
                                                                      : RejectReason::Active;
            if (result == ControlResult::StorageFailed)
            {
                storageOK = false;
                faultCause = FaultCause::ControlWrite;
            }
            if (ok)
                Serial.printf("[CONTROL] Guardado %s Ku=%lu/1000 Pu=%lu ms T=%lu C\n",
                              controlName(oven.control.mode), (unsigned long)oven.control.kuMilli,
                              (unsigned long)oven.control.periodMs, (unsigned long)oven.control.temperature);
            break;
        }
        case Action::Acknowledge:
            if (!local)
                break;
            if (oven.phase == Phase::SystemFault)
            {
                const auto result = acknowledgeSystem(
                    oven, now, storageOK, watchdogOK, inputOK, physical.heater, physical.fan,
                    []() { return networkReserveStart(); },
                    [now](const Oven& candidate)
                    {
                        if (!writeRun(storage, runRecord(candidate, lastStamp)))
                        {
                            storageOK = false;
                            faultCause = FaultCause::RunWrite;
                            return false;
                        }
                        lastSave = now;
                        return true;
                    });
                ok = result == SystemReset::Cleared;
                if (ok)
                    faultCause = FaultCause::None;
                else if (result == SystemReset::Watchdog)
                    commandReject = RejectReason::Watchdog;
                else if (result == SystemReset::Encoder)
                    commandReject = RejectReason::Encoder;
                else if (result == SystemReset::Sensor)
                    commandReject = RejectReason::SensorNotReady;
                else if (result == SystemReset::Storage)
                    commandReject = RejectReason::Storage;
            }
            else if (oven.phase == Phase::StorageFault)
                commandReject = RejectReason::Storage;
            else
            {
                ok = oven.acknowledge(now);
                if (!ok)
                    commandReject = RejectReason::SensorNotReady;
            }
            if (cfg::SERIAL_VERBOSE)
                Serial.printf("[RESET] aceptado=%d sensorFresco=%d temp=%.2f C\n", ok,
                              oven.fresh(now), oven.actual);
            break;
        case Action::RestartSensorCycle:
        case Action::ResetSensorFault:
        case Action::ResumeStopped:
        {
            const auto reserve = []() { return networkReserveStart(); };
            const auto save = [now]() { return persist(now); };
            const auto result = a == Action::ResetSensorFault
                ? resetSensorFault(oven, now, storageOK && watchdogOK, reserve, save)
                : a == Action::ResumeStopped
                    ? restartStoppedCycle(oven, now, storageOK && watchdogOK, reserve, save)
                    : restartSensorCycle(oven, now, storageOK && watchdogOK, reserve, save);
            ok = result == SensorRestartResult::Started || result == SensorRestartResult::Reset;
            commandReject = result == SensorRestartResult::NoSuspendedCycle ? RejectReason::NoSuspendedCycle
                            : result == SensorRestartResult::StorageFailed ? RejectReason::Storage
                            : result == SensorRestartResult::Interlocked ? RejectReason::Unavailable
                                                                       : RejectReason::SensorNotReady;
            Serial.printf("[SENSOR %s] resultado=%d aceptado=%d\n",
                          a == Action::ResetSensorFault ? "RESET" :
                          a == Action::ResumeStopped ? "RESUMIR" : "REANUDAR", (int)result, ok);
            break;
        }
        case Action::Temp:
            commandReject =
                oven.program.combined() ? RejectReason::ProgramMode : RejectReason::Invalid;
            ok = oven.setTemp(v, now);
            break;
        case Action::Hours:
            commandReject =
                oven.program.combined() ? RejectReason::ProgramMode : RejectReason::Invalid;
            ok = oven.setHours(v, now);
            break;
        case Action::TempDelta:
            commandReject =
                oven.program.combined() ? RejectReason::ProgramMode : RejectReason::Invalid;
            ok = oven.setTemp(oven.temp + v, now);
            break;
        case Action::HoursDelta:
            commandReject =
                oven.program.combined() ? RejectReason::ProgramMode : RejectReason::Invalid;
            ok = oven.setHours(oven.hours + v, now);
            break;
        case Action::PortalOn:
            networkPortal(true);
            ok = true;
            break;
        case Action::PortalOff:
            networkPortal(false);
            ok = true;
            break;
        case Action::SetClock:
            ok = setClock(v);
            break;
        case Action::SetTimeView:
            ok = storageOK && writeTimeView(storage, v);
            if (ok)
                timeView = (TimeView)v;
            else
                Serial.println("[UI] ERROR: no se pudo guardar el modo de tiempo");
            break;
        case Action::SelectManual:
            ok = local && oven.selectManual(now);
            commandReject = RejectReason::Active;
            break;
        case Action::SelectProgram:
            ok =
                local && local->revision == library.revision && oven.selectProgram(library, v, now);
            commandReject = active(oven.phase) || fault(oven.phase) ? RejectReason::Active
                                                                    : RejectReason::Changed;
            break;
        case Action::SaveSlot:
        case Action::DeleteSlot:
        case Action::SaveProgram:
        case Action::DeleteProgram:
        case Action::RenameProgram:
            ok = local && modifyLibrary(*local, now);
            break;
    }
    reconcile(now);
    if (ok)
        commandReject = RejectReason::None;
    if (!storageOK && a != Action::Status && a != Action::Stop)
        commandReject = RejectReason::Storage;
    return ok && (storageOK || a == Action::Status || a == Action::Stop || a == Action::PortalOn ||
                  a == Action::PortalOff);
}

// Arranque: salida segura, buses, watchdog, RTC, recuperacion NVS, sensor, interfaz y red.
void setup()
{
    // Fijar nivel OFF antes de configurar el GPIO como salida. El hardware debe asegurar OFF
    // tambien durante reset.
    digitalWrite(cfg::HEATER_SSR, cfg::HEATER_ACTIVE_LOW ? HIGH : LOW);
    digitalWrite(cfg::FAN_RELAY, cfg::FAN_ACTIVE_LOW ? HIGH : LOW);
    pinMode(cfg::HEATER_SSR, OUTPUT);
    pinMode(cfg::FAN_RELAY, OUTPUT);
    Serial.begin(115200);
    Serial.printf("\n=== HORNO v%s ===\n", cfg::VERSION);
    Serial.printf("SDA=%d SCL=%d ENC=%d/%d/%d DS=%d SSR=%d FAN=%d STEPS=%d\n", cfg::SDA_PIN,
                  cfg::SCL_PIN, cfg::ENC_A, cfg::ENC_B, cfg::ENC_SW, cfg::ONE_WIRE,
                  cfg::HEATER_SSR, cfg::FAN_RELAY, cfg::ENC_STEPS);
    Wire.begin(cfg::SDA_PIN, cfg::SCL_PIN);
    Wire.setClock(50000);
    Wire.setTimeOut(50);
    // Arduino ESP32 core 3.x (IDF 5). Subscribe this control task, not network task.
    esp_task_wdt_config_t wc{};
    wc.timeout_ms = 5000;
    wc.idle_core_mask = 0;
    wc.trigger_panic = true;
    if (esp_task_wdt_status(nullptr) != ESP_OK)
    {
        esp_err_t e = esp_task_wdt_init(&wc);
        if (e == ESP_ERR_INVALID_STATE)
            esp_task_wdt_reconfigure(&wc);
        esp_task_wdt_add(nullptr);
    }
    watchdogOK = esp_task_wdt_status(nullptr) == ESP_OK;
    // El RTC puede establecer la hora del sistema antes de conectar WiFi/TLS.
    rtcPresent = rtc.begin();
    if (rtcPresent)
    {
        DateTime d = rtc.now();
        rtcOK = !rtc.lostPower() && d.isValid() && validClockStamp(d.unixtime());
        if (rtcOK)
        {
            lastStamp = d.unixtime();
            timeval tv{(time_t)lastStamp, 0};
            settimeofday(&tv, nullptr);
        }
    }

    uint32_t now = millis();
    oven.begin(now);
    // Leer registro persistido. Un registro ausente usa defaults; uno corrupto provoca falla, no
    // inicio automatico.
    storageOK = storage.begin("horno", false);
    if (!storageOK)
        faultCause = FaultCause::StorageOpen;
    if (storageOK)
    {
        StoredControl savedControl;
        if (loadControl(storage, savedControl))
            oven.control = savedControl.settings;
        else
        {
            storageOK = false;
            faultCause = FaultCause::ControlRead;
        }
    }
    bool resumed = false;
    Phase persistedPhase = Phase::Idle;
    if (storageOK)
    {
        rtcManual = storage.getBool("rtc-manual", false);
        timeView = readTimeView(storage);
        Serial.printf("[UI] Modo de tiempo=%u\n", (unsigned)timeView);
        char clock[6];
        formatClock(rtcOK ? lastStamp : 0, clock);
        Serial.printf("[RTC] Local=%s modo=%s\n", clock, rtcManual ? "manual" : "automatico");
        Serial.printf("[NVS] Claves presentes: cycle=%d record-debug=%d record=%d\n",
                      storage.isKey(CYCLE_KEY), storage.isKey("record-debug"),
                      storage.isKey("record"));
        CycleLoad loaded;
        RunRecord saved;
        const bool hadRun = storage.isKey(RUN_KEY);
        const bool runOK = loadRun(storage, saved, loaded);
        const bool libraryOK =
            programStorage.begin("horno-prog", false) && loadLibrary(programStorage, library);
        if (runOK && libraryOK)
        {
            persistedPhase = storedPhaseForRecovery(saved, loaded);
            restoreRun(oven, saved, now);
            resumed = active(oven.phase);
            Serial.printf("[NVS] Fuente=%d restaurado %s T=%d H=%d transcurrido=%lu ms\n",
                          (int)loaded.source, phaseName(oven.phase), oven.temp, oven.hours,
                          (unsigned long)oven.elapsedMs);
            if (!hadRun && loaded.source == CycleSource::Defaults)
                Serial.println(
                    "[NVS] Sin registros previos: creados valores de fabrica 60 C / 8 h");
            if (loaded.stoppedLegacy)
                Serial.println(
                    "[NVS] Ciclo activo de record antiguo importado PARADO; nuevo inicio "
                    "explicito");
            if (resumed && lastStamp && saved.cycle.rtcStamp && lastStamp >= saved.cycle.rtcStamp)
                outageApprox = lastStamp - saved.cycle.rtcStamp;
        }
        else
        {
            storageOK = false;
            faultCause = runOK ? FaultCause::LibraryRead : FaultCause::RunRead;
            Serial.println("[NVS] ERROR: registro prioritario corrupto o migracion sin verificar");
            oven.fail(Phase::StorageFault, now);
        }
    }
    else
        oven.fail(Phase::StorageFault, now);
    // Preservar el ciclo tambien tras un firmware nuevo (reinicio software).
    // Watchdog/panic siguen siendo fallas, no una actualizacion normal.
    esp_reset_reason_t reason = esp_reset_reason();
    CycleReset cycleReset = CycleReset::Other;
    switch (reason)
    {
        case ESP_RST_POWERON:
            cycleReset = CycleReset::PowerOn;
            break;
        case ESP_RST_BROWNOUT:
            cycleReset = CycleReset::Brownout;
            break;
        case ESP_RST_EXT:
            cycleReset = CycleReset::External;
            break;
        case ESP_RST_SW:
            cycleReset = CycleReset::Software;
            break;
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
            cycleReset = CycleReset::Watchdog;
            break;
        case ESP_RST_PANIC:
            cycleReset = CycleReset::Panic;
            break;
        default:
            break;
    }
    bootReason = (int)reason;
    Serial.printf("[BOOT] Motivo reset=%d\n", bootReason);
    if (storageOK && recoveryBlocked(persistedPhase, cycleReset, watchdogOK))
    {
        faultCause = !watchdogOK ? FaultCause::Watchdog
                     : cycleReset == CycleReset::Watchdog ? FaultCause::WatchdogReset
                     : cycleReset == CycleReset::Panic ? FaultCause::PanicReset
                                                       : FaultCause::UnexpectedReset;
        oven.fail(Phase::SystemFault, now);
        resumed = false;
    }

    configureSensor();
    lastRequest = millis() - cfg::SENSOR_PERIOD_MS;
    // Configurar entradas de usuario. La pulsacion emite una accion, no toca el rele.
    display.begin();
    lcdRecovery.finished(millis());
    // La tarea de entrada tiene prioridad superior al loop, y no toca LCD, NVS ni red.
    // El loop conserva la propiedad exclusiva de Oven y Display.
    inputOK = inputBegin();
    if (!inputOK)
    {
        Serial.println("[UI] ERROR: no se pudo iniciar la tarea de entradas");
        if (storageOK)
        {
            faultCause = FaultCause::Encoder;
            oven.fail(Phase::SystemFault, millis());
        }
    }
    networkBegin();
    if (sensorRom == SensorRomState::Changed)
    {
        const char* notice = "Sensor: se detecto una sonda distinta al arrancar. ROM fijada para esta sesion.";
        networkNotice(notice);
        Serial.println(notice);
    }
    announced = oven.phase;
    announcedStep = oven.program.index;
    announcedSerial = oven.program.serial;
    if (resumed && active(oven.phase))
    {
        char b[100];
        if (outageApprox)
            snprintf(
                b, sizeof(b),
                "Alimentacion recuperada. Tiempo desde ultimo registro: %lu s. Ciclo retomado.",
                (unsigned long)outageApprox);
        else
            snprintf(b, sizeof(b), "Alimentacion recuperada. Ciclo retomado sin contar el corte.");
        networkNotice(b);
    }
    // Una falla de sensor sin ciclo arranca sin aviso: reconcile la informa si persiste.
    else if (fault(oven.phase) && !oven.sensorObserving() && oven.phase != Phase::SensorFault)
        networkNotice(snapshot().diagnostic);
    lastSave = millis();
    oven.lastTick = millis();
    reconcile(millis());
}

// Orden de cada iteracion: watchdog, sensor, control, encoder, acciones remotas, RTC y LCD.
void loop()
{
    if (watchdogOK && esp_task_wdt_reset() != ESP_OK)
    {
        watchdogOK = false;
        if (storageOK)
        {
            faultCause = FaultCause::Watchdog;
            oven.fail(Phase::SystemFault, millis());
        }
        applyOutputs();
    }
    uint32_t now = millis();
    sensorService(now);
    now = millis();
    oven.tick(now);
    reconcile(now);
    // Consumir eventos en orden. Ejecutar una confirmacion antes de procesar otro giro.
    // Limitar el lote evita que una cola llena retrase el control termico.
    InputEvent event;
    for (int i = 0; i < 32 && inputRead(event); ++i)
    {
        if (!networkOTAUpdating())
            lcdRecovery.input(millis());
        if (event == InputEvent::Tap)
            display.press(snapshot(), &library);
        else
            display.rotate((event == InputEvent::Right ? 1 : -1) * cfg::ENC_SIGN, snapshot(),
                           &library);

        LocalCommand local;
        if (display.read(local))
        {
            const Action a = local.action;
            const int v = local.value;
            bool ok = execute(a, v, &local);
            display.result(ok, commandReject);
            if (cfg::SERIAL_VERBOSE)
                Serial.printf("[ACCION] tipo=%d valor=%d aceptada=%d\n", (int)a, v, ok);
        }
    }

    Command c;
    // Consumir ordenes remotas con antiguedad inferior a 3 s en la cola. Reconocimiento
    // general, reloj y portal son locales; reanudar/reset_sensor solo admiten SensorFault estable.
    while (networkRead(c))
    {
        commandReject = RejectReason::Unavailable;
        bool allowed = remoteActionAllowed(c.action);
        bool ok = allowed && c.edit.action == c.action && c.edit.value == c.value &&
                  millis() - c.issued < 3000 && execute(c.action, c.value, &c.edit);
        networkReply({c.id, ok, snapshot(), commandReject, library});
    }

    // Actualizar perifericos despues de resolver el control y las ordenes.
    rtcService(millis());
    const auto lcdStatus = display.serviceRecovery();
    if (lcdStatus == Display::Recovery::Completed || lcdStatus == Display::Recovery::Failed)
        lcdRecovery.finished(millis());
    if (lcdStatus == Display::Recovery::Idle && !networkOTAUpdating() && lcdRecovery.due(millis()))
        display.requestRecovery();
    else if (lcdStatus != Display::Recovery::InProgress)
        display.render(snapshot(), &library);
    if (lcdReportPending && (lcdStatus == Display::Recovery::Failed ||
                             (lcdStatus == Display::Recovery::Completed && !display.recovering())))
    {
        lcdReportPending = false;
        networkNotice(lcdStatus == Display::Recovery::Completed
                          ? "LCD: resincronizacion completada y vista redibujada."
                          : "LCD: fallo de comunicacion I2C durante la recuperacion.");
    }
    debugReport(millis());
    delay(2);
}
