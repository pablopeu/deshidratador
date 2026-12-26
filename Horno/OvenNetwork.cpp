#include "OvenNetwork.h"
#include "Version.h"
#include "Secrets.h"
#include "OtaGate.h"
#include "TelegramPolicy.h"
#include "TelegramPrograms.h"
#include "TelegramReject.h"
#include "TelegramReport.h"
#include "StationRetry.h"
#include "RtcClock.h"
#include <ArduinoOTA.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/ArduinoOTA
#include <ESPmDNS.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/ESPmDNS
#include <mdns.h>  // https://github.com/espressif/esp-protocols/tree/master/components/mdns
#include <WiFi.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/WiFi
#include <WiFiClientSecure.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/NetworkClientSecure
#include <WiFiManager.h>  // https://github.com/tzapu/WiFiManager
#include <HTTPClient.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/HTTPClient
#include <ArduinoJson.h>  // https://github.com/bblanchon/ArduinoJson
#include <AsyncTelegram2.h>  // https://github.com/cotestatnt/AsyncTelegram2
#include <Preferences.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/Preferences
#include <atomic>  // C/C++ standard library (no Arduino library to install)
#include <time.h>  // C/C++ standard library (no Arduino library to install)
#include <string.h>  // C/C++ standard library
#include <esp_timer.h>  // https://github.com/espressif/esp-idf
#include <stdlib.h>  // C/C++ standard library (no Arduino library to install)

static_assert(sizeof(cfg::AP_PASSWORD) >= 9 && sizeof(cfg::AP_PASSWORD) <= 64,
              "Completar clave AP local de 8 a 63 caracteres en Secrets.h");
static_assert(sizeof(cfg::OTA_PASSWORD) > 1, "Completar clave OTA local en Secrets.h");

namespace
{
// Colas entre nucleos. Los atomicos publican solo indicadores; la red no modifica Oven ni el
// GPIO.
QueueHandle_t commands = nullptr, replies = nullptr, notices = nullptr, portalRequests = nullptr;
std::atomic<bool> connected{false}, ap{false}, botReady{false}, otaUpdating{false};
std::atomic<unsigned> otaProgress{0};
std::atomic<uint32_t> stationIP{0};
std::atomic<uint32_t> cycleStatus{0};
std::atomic<int> disconnectReason{-1};
// /debug activo: decide desde el control si un episodio de sensor sin ciclo se informa.
static std::atomic<bool> debugReports{false};
OtaGate otaGate;
// Buffers propios de red: evitar sumar varios KB al stack mientras TLS esta activo.
Reply controlReply;
RecipeOutput recipeOutput;
// La respuesta incluye el desglose de sensor y los datos del ensayo.
static_assert(sizeof(Command) <= 192 && sizeof(Reply) <= 1888, "Presupuesto de colas");

// Teclado de respuesta de Telegram, no botones inline.
constexpr char keyboard[] =
    "{\"keyboard\":[[\"Estado\",\"Iniciar\",\"Detener\",\"Resumir\"],[\"Temp -5\",\"Temp -1\","
    "\"Temp +1\",\"Temp +5\"],[\"Horas -1\",\"Horas +1\"],[\"Subprogramas\",\"Programas\"],"
    "[\"Ayuda\"]],\"resize_keyboard\":true}";
// Ayuda accesible tambien durante un borrador, sin consultar ni modificar control.
constexpr char telegramHelp[] =
    "Ayuda del horno\n\n"
    "/start: estado y teclado; no inicia.\n"
    "/estado: temperatura, fase, contador, paso y fallas del ciclo.\n"
    "/debug: activa o desactiva el detalle tecnico al final de los informes.\n"
    "/b1, /b2, /b3: estado cada 1, 2 o 3 h durante un ciclo. /b1 a /b99; /b0 apaga.\n"
    "/iniciar: ciclo NUEVO desde cero y primer paso; requiere estar sin falla.\n"
    "/detener: apaga las salidas y guarda el avance del ciclo. Cancela la reanudacion automatica.\n"
    "/resumir: retoma el ciclo detenido desde el mismo tiempo y paso, incluso tras un reinicio normal.\n\n"
    "Resistencia por SSR y ventilador independiente. Al finalizar, ENFRIANDO: resistencia OFF, "
    "ventilador hasta 35 C durante 30 s o maximo 20 min. Con sensor invalido completa el limite. "
    "OTA espera el fin del enfriamiento. /iniciar puede comenzar un ciclo nuevo; "
    "/detener apaga ambas salidas.\n\n"
    "CFG > PID-Autotune (solo local): Histeresis, PI o PID calibrado. Sin calibracion usa histeresis. "
    "Autotune local confirmado: 30-75 C, hasta 45 min, sin contar horas de secado. "
    "Al terminar, revisar y Guardar control; no inicia un ciclo. PI/PID usan ventanas SSR de 2 s. "
    "Durante autotune siguen disponibles las consultas, /detener y /pantalla.\n\n"
    "Sensor y recuperacion:\n"
    "Ante falla, resistencia OFF inmediata. Si hay un ciclo suspendido, espera "
    "3 lecturas frescas <83 C durante al menos 2 s y retoma tiempo y paso automaticamente, "
    "aunque la espera sea larga o haya un reinicio normal. LCD: REVISANDO / ESPERE. "
    "Las fallas recuperadas se cuentan en /estado y el aviso periodico.\n"
    "Sin un ciclo suspendido (parado, finalizado o cooldown), sigue monitoreando; al confirmar "
    "3 lecturas frescas <83 C durante 2 s vuelve solo a PARADO, sin iniciar. Sin /debug solo se "
    "avisa si la falla dura mas de 1 min.\n"
    "/reanudar (alias /reiniciar): retoma el ciclo interrumpido guardado, con su tiempo y "
    "paso. Si llevaba 7 de 8 h, queda 1 h. No suma la espera ni el apagon.\n"
    "Sin ciclo a retomar: no quedo identificado un ciclo interrumpido; puede ser una falla "
    "anterior a 1.7.6 o producida estando parado. El contador 00:00 no permite saberlo.\n"
    "/reset_sensor: reconoce SOLO sensor recuperado estable y deja PARADO; no inicia. "
    "Descarta la reanudacion pendiente. Luego /iniciar comienza un ciclo NUEVO desde cero. "
    "Para conservar tiempo y paso usa /reanudar antes de reconocer la falla. "
    "Sin ciclo suspendido, el horno vuelve solo a PARADO al recuperarse el sensor. "
    "Si /iniciar dice Revisar programa, volve a elegir con /usar P01 o /manual.\n"
    "Sobretemperatura: RESET exclusivamente local. "
    "Memoria/sistema no admiten estas ordenes.\n\n"
    "/temp 60: objetivo manual, 20-80 C. /time 8: duracion manual, 1-99 h.\n"
    "Temp +/-1, Temp +/-5 y Horas +/-1: ajustes manuales, tambien con el ciclo en marcha. "
    "En programas se rechazan.\n"
    "Subprogramas y Programas: asistente. Guardar no inicia.\n"
    "Atajos: /sub A 80 2; /programa P01 A-B-A-C; /nombre P01 FRUTAS; /usar P01; "
    "/manual; /borrar P01. Nombres ASCII de hasta 8 caracteres.\n"
    "/cancelar: descarta el borrador.\n"
    "/pantalla: resincroniza solo el LCD y redibuja la vista.\n"
    "Los avisos y /estado muestran el diagnostico de fallas. ERROR SISTEMA se reconoce en el LCD.\n\n"
    "Ayuda, /ayuda o /help: muestra este texto sin cerrar el borrador.";
static_assert(sizeof(telegramHelp) < 4096, "Ayuda dentro del limite de Telegram");

const char* sensorRomText(SensorRomState state)
{
    switch (state)
    {
        case SensorRomState::First: return "ROM registrada al arrancar";
        case SensorRomState::Same: return "misma ROM que en el arranque anterior";
        case SensorRomState::Changed: return "sonda distinta detectada al arrancar";
        case SensorRomState::Saved: return "usando la ROM guardada; no respondio al arrancar";
        case SensorRomState::Unverified: return "ROM identificada; guardado sin verificar";
        default: return "sin ROM identificada al arrancar";
    }
}

void sensorDuration(char* text, size_t size, uint64_t ms)
{
    const auto seconds = static_cast<unsigned long long>(ms / 1000u);
    snprintf(text, size, "%llu:%02llu:%02llu", seconds / 3600, seconds / 60 % 60, seconds % 60);
}

void appendSensorCounts(String& result, const char* scope, const SensorCounters& stats)
{
    char b[300], duration[24];
    sensorDuration(duration, sizeof(duration), stats.pauseMs);
    snprintf(b, sizeof(b),
             "\nSensor %s: %lu intentos, %lu fallidos, %lu CRC recuperados."
             "\nPausas: %lu. Tiempo en pausa: %s h."
             "\nSin presencia (conversion / antes de leer / despues de leer): %lu / %lu / %lu.",
             scope, (unsigned long)(stats.total.valid + stats.total.failed),
             (unsigned long)stats.total.failed, (unsigned long)stats.total.retried,
             (unsigned long)stats.pauses, duration,
             (unsigned long)stats.presence[0], (unsigned long)stats.presence[1],
             (unsigned long)stats.presence[2]);
    result += b;
}

void appendSensorReport(String& result, const Snapshot& s, const SensorCounters* base)
{
    constexpr const char* edgeNames[] = {"SSR ON", "SSR OFF", "Ventilador ON", "Ventilador OFF"};
    const auto& stats = s.sensorReport;
    result += "\nSonda: ";
    result += sensorRomText(s.sensorRom);
    result += '.';
    appendSensorCounts(result, "en el ciclo", stats.counts);
    const auto period = base ? stats.counts.since(*base) : stats.counts;
    if (base)
        appendSensorCounts(result, "desde el ultimo aviso", period);
    result += base ? "\nConmutaciones desde el ultimo aviso (validos al primer intento / CRC recuperados / fallidos):"
                   : "\nConmutaciones del ciclo (validos al primer intento / CRC recuperados / fallidos):";
    char b[144];
    for (unsigned i = 0; i <= SENSOR_EDGES; ++i)
    {
        const auto& attempts = i == SENSOR_EDGES ? period.quiet : period.near[i];
        snprintf(b, sizeof(b), "\n- %s %s%lu ms: %lu / %lu / %lu",
                 i == SENSOR_EDGES ? "Sin conmutacion en" : edgeNames[i],
                 i == SENSOR_EDGES ? "" : "hasta ",
                 (unsigned long)SENSOR_EDGE_WINDOW_MS,
                 (unsigned long)(attempts.valid - attempts.retried),
                 (unsigned long)attempts.retried, (unsigned long)attempts.failed);
        result += b;
    }
    if (stats.counts.pauses)
        result += "\nUltimas pausas (hora local y antiguedad de conmutaciones al fallar):";
    for (unsigned i = 0; i < 2 && i < stats.counts.pauses; ++i)
    {
        const auto& episode = stats.recent[i];
        char hour[24] = "sin hora", duration[24];
        if (validClockStamp(episode.stamp))
        {
            const auto local = localClockFields(episode.stamp);
            snprintf(hour, sizeof(hour), "%02d/%02d %02d:%02d:%02u", local.day, local.month,
                     local.hour, local.minute, (unsigned)(episode.stamp % 60));
        }
        sensorDuration(duration, sizeof(duration), episode.durationMs);
        snprintf(b, sizeof(b), "\n- %s | %s h%s | %s", hour, duration,
                 i == 0 && s.sensorObserving ? " en curso" : "", sensorIssueText(episode.issue));
        result += b;
        for (unsigned edge = 0; edge < SENSOR_EDGES; ++edge)
        {
            if (episode.edgeAge[edge] == NO_EDGE_AGE)
                snprintf(b, sizeof(b), "%s%s sin registro", edge ? "; " : "\n  ", edgeNames[edge]);
            else
                snprintf(b, sizeof(b), "%s%s hace %lu ms", edge ? "; " : "\n  ", edgeNames[edge],
                         (unsigned long)episode.edgeAge[edge]);
            result += b;
        }
    }
}

// Detalle tecnico que se agrega al informe solo con /debug: fases internas, GPIOs,
// regulador, diagnostico, fallas por tipo y telemetria de la sonda.
String debugReport(const Snapshot& s, bool includeCycleFaults, const SensorCounters* beaconBase)
{
    static const char* const phaseDebug[] = {"Idle",    "Preheat",  "Running", "Done",
                                             "SensorFault", "Overheat", "StorageFault",
                                             "SystemFault"};
    static const char* const waitDebug[] = {"sin paso", "subida", "bajada"};
    char b[300];
    String result = "\n--- DEBUG ---";
    const unsigned phase = (unsigned)s.phase;
    const unsigned wait = s.program.wait <= 2 ? s.program.wait : 0;
    if (s.program.combined())
        snprintf(b, sizeof(b),
                 "\nFase: %s | paso %lu/%lu | direccion del paso: %s | %lu s en espera | parada "
                 "guardada %s",
                 phaseDebug[phase < 8 ? phase : 7], (unsigned long)s.program.index + 1,
                 (unsigned long)s.program.count, waitDebug[wait],
                 (unsigned long)(s.preheatMs / 1000u), s.stoppedCycle ? "si" : "no");
    else
        snprintf(b, sizeof(b), "\nFase: %s | %lu s en espera | parada guardada %s",
                 phaseDebug[phase < 8 ? phase : 7], (unsigned long)(s.preheatMs / 1000u),
                 s.stoppedCycle ? "si" : "no");
    result += b;
    snprintf(b, sizeof(b),
             "\nResistencia SSR (GPIO %d): %s; ventilador, rele GPIO %d: %s\n"
             "Control: %s; potencia solicitada %.0f%%; calibracion: %s\n"
             "RTC: %s; OTA en curso: %s\n"
             "LCD: %lu errores de I2C; %lu resincronizaciones desde el arranque",
             cfg::HEATER_SSR, s.relay ? "ON" : "OFF", cfg::FAN_RELAY, s.fan ? "ON" : "OFF",
             controlName(s.control.mode), s.power, s.control.calibrated() ? "SI" : "NO",
             s.rtcOK ? "OK" : "ERROR", s.ota ? "si" : "no", (unsigned long)s.lcdErrors,
             (unsigned long)s.lcdRecoveries);
    result += b;
    if (s.diagnostic[0])
    {
        result += "\nDiagnostico: ";
        result += s.diagnostic;
    }
    if (s.tune != TuneState::None)
    {
        snprintf(b, sizeof(b), "\nAutotune: %s; objetivo %lu C. %s", tuneName(s.tune),
                 (unsigned long)s.tuneTarget,
                 s.tune == TuneState::Ready ? "Revisar y Guardar solo en CFG > PID-Autotune."
                                           : "Inicio y guardado solo locales.");
        result += b;
        if (s.tune == TuneState::Unstable)
        {
            describeTuneInstability(b, sizeof(b), s.tuneStability);
            result += "\n";
            result += b;
            const auto& d = s.tuneStability;
            if (d.reason != TuneInstability::None)
            {
                snprintf(b, sizeof(b),
                         "\n4 ciclos (amplitud C / periodo s): %.2f/%.1f, %.2f/%.1f, %.2f/%.1f, %.2f/%.1f.",
                         d.amplitudes[0], d.periods[0] / 1000.0f,
                         d.amplitudes[1], d.periods[1] / 1000.0f,
                         d.amplitudes[2], d.periods[2] / 1000.0f,
                         d.amplitudes[3], d.periods[3] / 1000.0f);
                result += b;
            }
        }
        describeTuneStop(b, sizeof(b), s.tune, s.tuneTimeout, s.tuneRise, s.tuneTarget);
        if (b[0])
        {
            result += '\n';
            result += b;
        }
        if (s.tune == TuneState::Running)
        {
            snprintf(b, sizeof(b), "\nEnsayo: %lu:%02lu; periodos %u/5, maximo 45 min.",
                     (unsigned long)(s.tuneElapsed / 60000),
                     (unsigned long)(s.tuneElapsed / 1000 % 60), s.tuneCycles);
            result += b;
        }
    }
    if (includeCycleFaults)
    {
        const auto& counts = s.cycleFaults;
        const unsigned long total = (unsigned long)counts.sensor + counts.overheat +
                                    counts.storage + counts.system;
        if (total)
            snprintf(b, sizeof(b),
                     "\nFallas registradas del ciclo: %lu\n"
                     "Sensor: %lu | Sobretemperatura: %lu | Memoria: %lu | Sistema: %lu",
                     total, (unsigned long)counts.sensor, (unsigned long)counts.overheat,
                     (unsigned long)counts.storage, (unsigned long)counts.system);
        else
            snprintf(b, sizeof(b), "\nFallas registradas del ciclo: 0");
        result += b;
        for (unsigned i = 1; i < static_cast<unsigned>(SensorIssue::Count); ++i)
        {
            if (counts.sensorByIssue[i])
            {
                snprintf(b, sizeof(b), "\n- Sensor / %s: %lu",
                         sensorIssueText(static_cast<SensorIssue>(i)),
                         (unsigned long)counts.sensorByIssue[i]);
                result += b;
            }
        }
        appendSensorReport(result, s, beaconBase);
    }
    // Los contadores de sensor y LCD son RAM: dicen desde cuando cuentan, y la version
    // instalada queda al final para llevar registro en el chat.
    const uint64_t up = (uint64_t)(esp_timer_get_time() / 1000000LL);
    if (up >= 3600u)
        snprintf(b, sizeof(b),
                 "\nEncendido hace: %llu h %02llu min (contadores de sensor y LCD desde ese "
                 "momento)",
                 (unsigned long long)(up / 3600u), (unsigned long long)(up / 60u % 60u));
    else
        snprintf(b, sizeof(b), "\nEncendido hace: %llu min %02llu s (contadores de sensor y LCD "
                               "desde ese momento)",
                 (unsigned long long)(up / 60u), (unsigned long long)(up % 60u));
    result += b;
    snprintf(b, sizeof(b), "\nFirmware: v%s", cfg::VERSION);
    result += b;
    return result;
}

// Informe llano para el usuario y, con /debug, el detalle tecnico al final.
String report(const Snapshot& s, bool includeCycleFaults = false,
              const SensorCounters* beaconBase = nullptr, bool debug = false)
{
    ReportText plain;
    plainReport(plain, s, includeCycleFaults);
    String result(plain.text);
    if (debug)
        result += debugReport(s, includeCycleFaults, beaconBase);
    return result;
}
// Aceptar solo enteros positivos de hasta tres digitos; los limites se validan en Oven.
bool parseInt(String v, int& n)
{
    v.trim();
    if (!v.length() || v.length() > 3)
        return false;
    for (unsigned i = 0; i < v.length(); i++)
        if (v[i] < '0' || v[i] > '9')
            return false;
    n = v.toInt();
    return true;
}

// Aceptar ID numerico positivo del chat privado autorizado.
int64_t parseID(const char* s)
{
    if (!s || !*s)
        return 0;
    for (const char* p = s; *p; p++)
        if (*p < '0' || *p > '9')
            return 0;
    char* end = nullptr;
    long long id = strtoll(s, &end, 10);
    return end && !*end && id > 0 ? id : 0;
}

// Recepcion directa de Telegram Bot API. AsyncTelegram2 se conserva para
// getMe/begin y envio. No ejecutar dos consumidores de getUpdates a la vez.
// Las conexiones HTTPS se cierran al terminar cada consulta. Nunca registrar
// la URL completa porque contiene el token secreto del bot.
bool telegramQuery(const String& token, const char* method, const char* payload, JsonDocument& doc)
{
    WiFiClientSecure tls;
    tls.setCACert(telegram_cert);
    tls.setHandshakeTimeout(10);
    tls.setTimeout(8000);

    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(8000);
    http.setReuse(false);
    http.useHTTP10(true);

    String url = String("https://api.telegram.org/bot") + token + "/" + method;
    if (!http.begin(tls, url))
    {
        Serial.printf("[TG API] %s: no se pudo iniciar HTTPS\n", method);
        return false;
    }

    http.addHeader("Content-Type", "application/json");
    const int status = http.POST(String(payload));
    if (status <= 0)
    {
        Serial.printf("[TG API] %s: transporte=%d (%s)\n", method, status,
                      HTTPClient::errorToString(status).c_str());
        http.end();
        return false;
    }

    // Solo se solicita un mensaje por consulta. No imprimir el JSON recibido:
    // puede contener datos privados. Mostrar errores de API sin el token.
    const String body = http.getString();
    http.end();
    const DeserializationError error = deserializeJson(doc, body);
    if (error)
    {
        Serial.printf("[TG API] %s HTTP=%d JSON=%s\n", method, status, error.c_str());
        return false;
    }
    if (status != 200 || !(doc["ok"] | false))
    {
        String description = doc["description"] | "sin descripcion";
        description.replace(token, "[oculto]");
        Serial.printf("[TG API] %s HTTP=%d API=%d %s\n", method, status, doc["error_code"] | 0,
                      description.c_str());
        return false;
    }
    return true;
}

// ID de actualizacion y de usuarios en 64 bits. El chat configurado puede
// superar UINT32_MAX. No convertir ninguno de estos campos con String::toInt.
struct ReceivedMessage
{
    int64_t chatId = 0;
    int64_t senderId = 0;
    int64_t date = 0;
    bool isText = false;
    String text;
};

void telegramWebhookInfo(const String& token)
{
#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    DynamicJsonDocument doc(4096);
#endif
    if (telegramQuery(token, "getWebhookInfo", "{}", doc))
    {
        const char* url = doc["result"]["url"] | "";
        Serial.printf("[TG API] webhook=%s pendientes=%d\n",
                      *url ? "ACTIVO (impide polling)" : "NO",
                      doc["result"]["pending_update_count"] | 0);
    }
}

bool telegramPoll(const String& token, int64_t& offset, ReceivedMessage& out, bool& pollOK)
{
#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    DynamicJsonDocument doc(8192);
#endif
    char payload[160];
    snprintf(payload, sizeof(payload),
             "{\"offset\":%lld,\"limit\":1,\"timeout\":0,\"allowed_updates\":[\"message\"]}",
             (long long)offset);
    pollOK = telegramQuery(token, "getUpdates", payload, doc);
    if (!pollOK)
        return false;

    JsonArrayConst updates = doc["result"].as<JsonArrayConst>();
    if (updates.isNull())
    {
        Serial.println("[TG API] getUpdates: result no es un array");
        pollOK = false;
        return false;
    }
    if (!updates.size())
        return false;

    JsonObjectConst update = updates[0].as<JsonObjectConst>();
    if (!update["update_id"].is<int64_t>())
    {
        Serial.println("[TG API] getUpdates: update_id invalido");
        pollOK = false;
        return false;
    }
    const int64_t updateId = update["update_id"].as<int64_t>();
    // Reconocer la actualizacion en la proxima consulta, incluso si no es
    // texto o no esta autorizada. Evitar atascarse en un mensaje no admitido.
    offset = updateId + 1;
    JsonObjectConst message = update["message"].as<JsonObjectConst>();
    out.chatId = message["chat"]["id"].as<int64_t>();
    out.senderId = message["from"]["id"].as<int64_t>();
    out.date = message["date"].as<int64_t>();
    const char* chatType = message["chat"]["type"] | "";
    out.isText = message["text"].is<const char*>() && strcmp(chatType, "private") == 0;
    if (out.isText)
        out.text = message["text"].as<const char*>();
    Serial.printf("[TG API] update=%lld siguiente=%lld\n", (long long)updateId, (long long)offset);
    return true;
}

// Tarea FreeRTOS de red. Toda operacion potencialmente lenta queda fuera del loop de control.
void task(void*)
{
    // NVS de red separada del registro termico. No imprimir el token del bot.
    Preferences p;
    const bool netStorageOK = p.begin("horno-net", false);
    if (!netStorageOK)
        Serial.println("[NET] ERROR: NVS de red no disponible");
    constexpr char beaconKey[] = "beacon-hours";
    StatusBeacon beacon;
    SensorCounters lastBeacon{};
    uint32_t lastBeaconSerial = 0;
    if (netStorageOK)
        beacon.configure(p.getUChar(beaconKey, 0), millis());
    // /debug alterna el detalle tecnico de los informes; solo cambia su texto.
    constexpr char debugKey[] = "debug-report";
    bool debugOn = netStorageOK && p.getBool(debugKey, false);
    debugReports = debugOn;
    auto beaconStatus = [&]()
    {
        const unsigned hours = beacon.interval();
        char message[90];
        if (hours)
            snprintf(message, sizeof(message), "Aviso periodico: cada %u h durante el ciclo.", hours);
        else
            snprintf(message, sizeof(message), "Aviso periodico: desactivado.");
        return String(message);
    };
    String token = p.getString("token", "");
    String idText = p.getString("chat", "");
    int64_t owner = parseID(idText.c_str());
    Serial.printf("[TG] Token=%s chat autorizado=%lld\n", token.length() ? "guardado" : "ausente",
                  (long long)owner);
    // Usar siempre la clave fija, incluso si existe una antigua clave aleatoria en NVS.
    // No borrar las credenciales WiFi ni los datos de Telegram ya guardados.
    Serial.println("Portal local Horno-Setup: clave configurada localmente");
    // Portal AP no bloqueante respecto de la tarea de red; control termico independiente.
    WiFiManager wm;
    wm.setDebugOutput(false);
    wm.setConfigPortalBlocking(false);
    wm.setConnectTimeout(10);
    wm.setSaveConnectTimeout(10);
    wm.setShowInfoErase(false);
    wm.setShowInfoUpdate(false);
    const char* menu[] = {"wifi", "param", "exit"};
    wm.setMenu(menu, 3);
    // WiFiManager registers upload routes even if its Update button is hidden.
    // Register deny handlers FIRST, before WiFiManager registers its own handlers.
    wm.setWebServerCallback(
        [&]()
        {
            auto deny = [&]()
            {
                wm.server->send(403, "text/plain", "Use ArduinoOTA on the local WiFi network.");
            };
            wm.server->on("/update", HTTP_ANY, deny);
            wm.server->on("/u", HTTP_POST, deny,
                          []()
                          {
                          });
        });
    // Configurar callbacks OTA. El LCD consulta indicadores atomicos; los callbacks no acceden al
    // LCD ni al rele.
    ArduinoOTA.setHostname(cfg::OTA_HOSTNAME);
    ArduinoOTA.setPort(cfg::OTA_PORT);
    ArduinoOTA.setPassword(cfg::OTA_PASSWORD);
    // Mantener el nombre local aunque se retire el anuncio de actualizaciones.
    ArduinoOTA.setMdnsEnabled(false);
    ArduinoOTA.setRebootOnSuccess(true);
    ArduinoOTA.onStart(
        []()
        {
            otaProgress.store(0);
            otaUpdating.store(true);
            Serial.println("OTA: actualizando; salida bloqueada");
        });
    ArduinoOTA.onProgress(
        [](unsigned int done, unsigned int total)
        {
            otaProgress.store(total ? (unsigned)((uint64_t)done * 100u / total) : 0u);
        });
    ArduinoOTA.onEnd(
        []()
        {
            otaProgress.store(100);
            Serial.println("OTA: finalizada; reiniciando");
        });
    ArduinoOTA.onError(
        [](ota_error_t error)
        {
            Serial.printf("OTA: error %u\n", (unsigned)error);
        });
    bool otaStarted = false;
    bool mdnsStarted = false, otaAdvertised = false;
    constexpr uint32_t otaDiscoveryRetryMs = 2000;
    uint32_t lastOtaDiscoveryAttempt = 0;
    // Dejar de anunciar OTA cuando el ciclo esta activo, no hay WiFi o se abre el portal.
    auto stopOTA = [&]()
    {
        if (otaAdvertised)
        {
            MDNS.disableArduino();
            otaAdvertised = false;
        }
        if (otaStarted)
        {
            ArduinoOTA.end();
            otaStarted = false;
        }
    };
    // Campos adicionales del portal: token y chat autorizado.
    WiFiManagerParameter tp("token", "Token Telegram (vacio = conservar)", "", 120,
                            "type='password'");
    WiFiManagerParameter ip("chat", "ID de TU usuario de Telegram (no del bot)", idText.c_str(),
                            24);
    wm.addParameter(&tp);
    wm.addParameter(&ip);
    bool changed = false;
    bool closeAfterSave = false;

    // Los campos vacios conservan lo guardado. No sobrescribir credenciales con
    // un formulario WiFi sin parametros ni imprimir el token por serie.
    auto save = [&]() -> bool
    {
        String newToken = tp.getValue();
        newToken.trim();
        String newId = ip.getValue();
        newId.trim();
        if (!netStorageOK || (newToken.length() && newToken.indexOf(':') <= 0) ||
            (newId.length() && !parseID(newId.c_str())))
        {
            Serial.println("[NET] ERROR: parametros Telegram invalidos o NVS no disponible");
            return false;
        }

        bool ok = true;
        if (newToken.length() && newToken != token)
        {
            if (p.putString("token", newToken) == newToken.length())
            {
                token = newToken;
                changed = true;
            }
            else
                ok = false;
        }
        if (newId.length() && newId != idText)
        {
            if (p.putString("chat", newId) == newId.length())
            {
                idText = newId;
                owner = parseID(idText.c_str());
                changed = true;
            }
            else
                ok = false;
        }
        Serial.printf("[NET] Telegram: token=%s chat=%s NVS=%s\n",
                      token.length() ? "guardado" : "no configurado",
                      owner ? "guardado" : "no configurado", ok ? "OK" : "ERROR");
        return ok;
    };
    // Al guardar solo Telegram, cerrar el portal si ya hay WiFi. Si aun no hay
    // red, conservar el AP para poder configurar el SSID. Cerrar fuera del callback HTTP.
    wm.setSaveParamsCallback(
        [&]()
        {
            closeAfterSave = save();
        });
    wm.setSaveConfigCallback(
        [&]()
        {
            closeAfterSave = save();
        });
    // Iniciar con credenciales guardadas. No abrir un AP automaticamente.
    WiFi.onEvent(
        [](arduino_event_id_t event, arduino_event_info_t info)
        {
            if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
                disconnectReason.store(info.wifi_sta_disconnected.reason);
        });
    auto startStation = [&]()
    {
        // Solo se usa fuera del portal: no modificar SSID/clave ni borrar NVS.
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        WiFi.setSleep(false);
        WiFi.begin();
    };
    startStation();
    StationRetry stationRetry(cfg::WIFI_RETRY_MS, millis());
    Serial.println("[NET] STA permanente; reconexion automatica y reintento cada 30 s");
    configTime(0, 0, "pool.ntp.org", "time.google.com");
    // Validar TLS con CA de AsyncTelegram2; requiere hora del sistema valida.
    WiFiClientSecure client;
    client.setCACert(telegram_cert);
    client.setHandshakeTimeout(5);
    client.setTimeout(3000);
    AsyncTelegram2* bot = nullptr;
    String liveToken;
    uint32_t nextTry = 0, portalStart = 0, seq = 0;
    bool wasConnected = false, wasInAP = false;
    int64_t updateOffset = 0;
    uint32_t lastPoll = 0, lastPollLog = 0;
    constexpr uint32_t POLL_MS = 2000;
    Notice waiting{};
    bool hasNotice = false;
    uint32_t lastNoticeTry = 0;
    unsigned noticeAttempts = 0;

    // Un cliente TLS independiente evita mezclar respuestas de sendMessage
    // con las de getUpdates, ahora consultadas directamente por HTTPS.
    // wait=true solicita una respuesta HTTP de Telegram, no solo el envio TCP.
    // Se usa tambien para los avisos: no reintentar indefinidamente.
    TelegramPrograms programDialog;
    RecipeKeys programKeys = RecipeKeys::Main;
    auto sendReply = [&](const char* message, bool withKeyboard = true,
                         const char* customKeyboard = nullptr) -> bool
    {
        WiFiClientSecure txClient;
        txClient.setCACert(telegram_cert);
        txClient.setHandshakeTimeout(5);
        txClient.setTimeout(3000);
        AsyncTelegram2 tx(txClient);
        tx.setTelegramToken(liveToken.c_str());
        tx.setFormattingStyle(0);
        TBMessage recipient{};
        recipient.chatId = owner;
        char keys[512];
        snprintf(keys, sizeof(keys), "%s", customKeyboard ? customKeyboard : keyboard);
        bool ok = tx.sendMessage(recipient, message, withKeyboard ? keys : nullptr, true);
        txClient.stop();
        Serial.printf("[TG TX] %s (respuesta HTTP)\n", ok ? "OK" : "ERROR");
        return ok;
    };
    // Espera acotada solo en red; las colas transportan datos, nunca referencias a control.
    auto requestControl = [&](Command& c, Reply& r) -> bool
    {
        c.issued = millis();
        c.edit.action = c.action;
        c.edit.value = c.value;
        if (xQueueSend(commands, &c, 0) != pdTRUE)
            return false;
        const uint32_t started = millis();
        while (millis() - started < 2000)
            if (xQueueReceive(replies, &r, pdMS_TO_TICKS(50)) == pdTRUE && r.id == c.id)
                return true;
        return false;
    };
    // Destruir instancia anterior antes de reconectar o cambiar credenciales.
    auto disconnectBot = [&]()
    {
        botReady.store(false);
        programDialog.reset();
        programKeys = RecipeKeys::Main;
        if (bot)
        {
            delete bot;
            bot = nullptr;
        }
        client.stop();
    };
    // Ciclo de red: portal, OTA, reconexion, mensajes y avisos. La tarea de control sigue
    // ejecutandose.
    for (;;)
    {
        uint32_t now = millis();
        bool request;
        // El AP solo se activa por una solicitud local encolada desde el LCD.
        if (xQueueReceive(portalRequests, &request, 0) == pdTRUE)
        {
            if (request && !wm.getConfigPortalActive())
            {
                stopOTA();
                disconnectBot();
                // No volver a mostrar un token previamente ingresado.
                tp.setValue("", 120);
                ip.setValue(idText.c_str(), 24);
                closeAfterSave = false;
                wm.startConfigPortal("Horno-Setup", cfg::AP_PASSWORD);
                portalStart = millis();
            }
            else if (!request && wm.getConfigPortalActive())
                wm.stopConfigPortal();
        }
        if (wm.getConfigPortalActive())
        {
            const bool wifiSaved = wm.process();
            // WiFiManager normalmente cierra el AP al conectar. Si la version
            // instalada lo mantiene abierto, cerrar explicitamente tras el guardado.
            if (wm.getConfigPortalActive() &&
                (wifiSaved || (closeAfterSave && WiFi.status() == WL_CONNECTED) ||
                 millis() - portalStart >= cfg::PORTAL_MS))
                wm.stopConfigPortal();
            closeAfterSave = false;
        }
        bool inAP = wm.getConfigPortalActive();
        ap.store(inAP);
        // WiFiManager puede alterar el modo STA y el auto-reconnect. Restablecer
        // ambos al salir del portal, sin interrumpir una conexion que ya funciona.
        if (wasInAP && !inAP)
        {
            WiFi.mode(WIFI_STA);
            WiFi.setAutoReconnect(true);
            WiFi.setSleep(false);
            Serial.println("[NET] Portal cerrado; STA permanente");
        }
        const IPAddress address = WiFi.localIP();
        const uint32_t packed = (uint32_t(address[0]) << 24) | (uint32_t(address[1]) << 16) |
                                (uint32_t(address[2]) << 8) | uint32_t(address[3]);
        bool online = WiFi.status() == WL_CONNECTED && packed != 0;
        stationIP.store(online ? packed : 0);
        connected.store(online);
        const int reason = disconnectReason.exchange(-1);
        if (reason >= 0)
            Serial.printf("[NET] STA desconectada; motivo ESP32=%d estado=%d\n", reason,
                          (int)WiFi.status());
        if (online && !wasConnected)
            Serial.printf("[NET] WiFi conectado: %s\n", address.toString().c_str());
        else if (!online && wasConnected)
            Serial.printf("[NET] WiFi sin IP; estado=%d\n", (int)WiFi.status());
        // No hay dependencia del estado termico. Dar tiempo al DHCP y al
        // auto-reconnect antes de reiniciar un intento con las credenciales guardadas.
        if (stationRetry.due(millis(), online, inAP))
        {
            Serial.printf("[NET] Reintento STA; estado=%d modo=%d\n", (int)WiFi.status(),
                          (int)WiFi.getMode());
            startStation();
        }
        wasInAP = inAP;
        // No OTA in AP mode or while the control task owns the live-cycle lock.
        // Reserve before handle(): it may receive the whole firmware before returning.
        if (online && !inAP && otaGate.takeOta())
        {
            if (!otaStarted)
            {
                ArduinoOTA.begin();
                otaStarted = true;
                lastOtaDiscoveryAttempt = now - otaDiscoveryRetryMs;
                Serial.printf("OTA: %s, puerto %u\n", address.toString().c_str(), cfg::OTA_PORT);
            }
            if (!otaAdvertised && now - lastOtaDiscoveryAttempt >= otaDiscoveryRetryMs)
            {
                lastOtaDiscoveryAttempt = now;
                if (!mdnsStarted)
                    mdnsStarted = MDNS.begin(cfg::OTA_HOSTNAME);
                if (mdnsStarted)
                {
                    // Mismos datos que ArduinoOTA para que el IDE solicite la clave.
                    mdns_txt_item_t txt[] = {
                        {"board", ARDUINO_VARIANT}, {"tcp_check", "no"},
                        {"ssh_upload", "no"}, {"auth_upload", "yes"}
                    };
                    const esp_err_t result = mdns_service_add(nullptr, "_arduino", "_tcp",
                                                              cfg::OTA_PORT, txt, 4);
                    otaAdvertised = result == ESP_OK;
                    if (otaAdvertised)
                        Serial.printf("OTA: anunciado %s.local\n", cfg::OTA_HOSTNAME);
                    else
                        Serial.printf("OTA: fallo anuncio mDNS (%s)\n", esp_err_to_name(result));
                }
            }
            ArduinoOTA.handle();
            // Success normally reboots before returning. On failure, the old app continues.
            otaUpdating.store(false);
            otaGate.giveOta();
        }
        else
        {
            stopOTA();
        }
        // Reconectar usando la configuracion recien guardada.
        if (changed)
        {
            disconnectBot();
            updateOffset = 0;
            changed = false;
            nextTry = millis();
        }
        if (!online || inAP || !owner || !token.length())
        {
            if (bot)
                disconnectBot();
        }
        if (online && !wasConnected)
            configTime(0, 0, "pool.ntp.org", "time.google.com");
        wasConnected = online;
        // El bot necesita WiFi, chat, token y hora valida.
        if (online && !inAP && owner && token.length() && time(nullptr) > 1700000000)
        {
            // Reintentar conexion con intervalo de 15 s si falla begin().
            if (!bot && (int32_t)(now - nextTry) >= 0)
            {
                liveToken = token;
                bot = new AsyncTelegram2(client);
                bot->setTelegramToken(liveToken.c_str());
                bot->setUpdateTime(1000);
                bot->setFormattingStyle(0);
                if (bot->begin())
                {
                    botReady.store(true);
                    Serial.printf("[TG] Bot @%s conectado; chat autorizado=%lld UTC=%lld\n",
                                  bot->getBotName(), (long long)owner, (long long)time(nullptr));
                    // begin solo identifica el bot; no utilizar su socket para polling.
                    client.stop();
                    telegramWebhookInfo(liveToken);
                    lastPoll = millis() - POLL_MS;
                    lastPollLog = millis() - 10000u;
                }
                else
                {
                    Serial.println("[TG] ERROR begin(): revisar token, TLS y hora UTC");
                    disconnectBot();
                    nextTry = millis() + 15000;
                }
            }
            if (bot)
            {
                ReceivedMessage msg;
                bool received = false;
                if (millis() - lastPoll >= POLL_MS)
                {
                    lastPoll = millis();
                    bool pollOK = false;
                    received = telegramPoll(liveToken, updateOffset, msg, pollOK);
                    if (pollOK && !received && millis() - lastPollLog >= 10000u)
                    {
                        Serial.println("[TG POLL] HTTP 200 OK; sin mensajes pendientes");
                        lastPollLog = millis();
                    }
                }
                if (received)
                {
                    // Filtrar por tipo de mensaje, chat y remitente. No aceptar ordenes de otros
                    // usuarios.
                    Serial.printf(
                        "[TG RX] tipo=%d chat=%lld remitente=%lld autorizado=%lld edad=%lld s\n",
                        (int)msg.isText, (long long)msg.chatId, (long long)msg.senderId,
                        (long long)owner, (long long)time(nullptr) - (long long)msg.date);
                    if (msg.isText && telegramAuthorized(owner, msg.chatId, msg.senderId))
                    {
                        String text = msg.text;
                        text.trim();
                        // Descartar mensajes antiguos para evitar ejecutar comandos acumulados
                        // tras una desconexion.
                        if (telegramFresh((int64_t)time(nullptr), (int64_t)msg.date))
                        {
                            // Traducir texto a Action; no aplicar cambios en este nucleo.
                            Command c{Action::Status, 0, ++seq, millis()};
                            bool known = true;
                            int debugToggle = 0;  // 1 alternar, -1 no se pudo guardar
                            if (text == "Iniciar" || text == "/iniciar")
                                c.action = Action::Start;
                            else if (text == "Detener" || text == "/detener")
                                c.action = Action::Stop;
                            else if (telegramScreenReset(text.c_str()))
                                c.action = Action::ResetDisplay;
                            else if (telegramSensorReset(text.c_str()))
                                c.action = Action::ResetSensorFault;
                            // Resumir y Reanudar ciclo solo actuan como texto suelto fuera de un
                            // borrador; con barra siempre. Asi pueden usarse como nombre.
                            else if (telegramResumeStopped(text.c_str()) &&
                                     (text == "/resumir" || !programDialog.active()))
                                c.action = Action::ResumeStopped;
                            else if (telegramSensorRestart(text.c_str()) &&
                                     (text == "/reanudar" || text == "/reiniciar" || !programDialog.active()))
                                c.action = Action::RestartSensorCycle;
                            else if (const int step = telegramTempStep(text.c_str()))
                            {
                                c.action = Action::TempDelta;
                                c.value = step;
                            }
                            else if (text == "Horas +1" || text == "Horas -1")
                            {
                                c.action = Action::HoursDelta;
                                c.value = text.endsWith("+1") ? 1 : -1;
                            }
                            else if (text.startsWith("/temp "))
                            {
                                c.action = Action::Temp;
                                known = parseInt(text.substring(6), c.value);
                            }
                            else if (text.startsWith("/time "))
                            {
                                c.action = Action::Hours;
                                known = parseInt(text.substring(6), c.value);
                            }
                            else if (telegramDebugToggle(text.c_str()))
                                debugToggle = 1;  // Se aplica abajo y se responde con el estado.
                            else if (text != "Estado" && text != "/estado" && text != "/start")
                                known = false;
                            // En un borrador, el texto Iniciar puede ser un nombre. El
                            // comando explicito /iniciar sigue disponible y Detener siempre manda.
                            if (text == "Iniciar" && programDialog.active())
                                known = false;
                            if (debugToggle > 0)
                            {
                                const bool wanted = !debugOn;
                                if (!netStorageOK || p.putBool(debugKey, wanted) != 1 ||
                                    p.getBool(debugKey, !wanted) != wanted)
                                    debugToggle = -1;
                                else
                                {
                                    debugOn = wanted;
                                    debugReports = wanted;
                                }
                            }
                            if (text == "Ayuda" || text == "/ayuda" || text == "/help")
                                sendReply(telegramHelp, true, recipeKeyboard(programKeys));
                            else if (const int interval = telegramBeaconCommand(text.c_str()); interval >= 0)
                            {
                                const auto hours = static_cast<uint8_t>(interval);
                                if (!netStorageOK || (hours != beacon.interval() &&
                                    (p.putUChar(beaconKey, hours) != sizeof(hours) ||
                                     p.getUChar(beaconKey, 255) != hours)))
                                    sendReply("No se pudo guardar el intervalo del aviso.", false);
                                else
                                {
                                    if (hours != beacon.interval())
                                        beacon.configure(hours, millis());
                                    sendReply(beaconStatus().c_str(), false);
                                }
                            }
                            else if (!known)
                            {
                                Reply& catalog = controlReply;
                                Command query{Action::Status, 0, ++seq, millis()};
                                if (!requestControl(query, catalog))
                                    sendReply(
                                        "Sin respuesta del controlador. Consultar Estado antes de "
                                        "repetir.");
                                else
                                {
                                    RecipeOutput& output = recipeOutput;
                                    if (programDialog.consume(text.c_str(), catalog.library,
                                                              millis(), output))
                                    {
                                        programKeys = output.keys;
                                        if (!output.emit)
                                            sendReply(output.text, true,
                                                      recipeKeyboard(programKeys));
                                        else
                                        {
                                            Command change{output.command.action,
                                                           output.command.value, ++seq, millis()};
                                            change.edit = output.command;
                                            Reply& result = controlReply;
                                            if (!requestControl(change, result))
                                                sendReply(
                                                    "Sin respuesta del controlador. Consultar "
                                                    "Programas o Subprogramas antes de repetir.",
                                                    true, recipeKeyboard(programKeys));
                                            else if (!result.ok)
                                            {
                                                // El asistente ya volvio al teclado principal.
                                                char detail[240];
                                                String error =
                                                    telegramRejectDetail(
                                                        change.action, change.value,
                                                        result.reason, result.state, detail,
                                                        sizeof(detail))
                                                        ? String("Operacion rechazada: ") + detail +
                                                              "."
                                                        : String("Operacion rechazada: ") +
                                                              rejectText(result.reason) +
                                                              ". Volve a consultar la biblioteca.";
                                                sendReply(error.c_str(), true,
                                                          recipeKeyboard(programKeys));
                                            }
                                            else
                                            {
                                                String response =
                                                    String(output.text) + "\n" +
                                                    report(result.state, false, nullptr, debugOn);
                                                sendReply(response.c_str(), true,
                                                          recipeKeyboard(programKeys));
                                            }
                                        }
                                    }
                                    else
                                        sendReply(telegramHelp);
                                }
                            }
                            // Esperar respuesta correlacionada por id hasta 2 s; no reenviar
                            // automaticamente.
                            else
                            {
                                Reply& r = controlReply;
                                if (requestControl(c, r))
                                {
                                    String out;
                                    if (r.ok)
                                        out = "";
                                    else
                                    {
                                        char detail[240];
                                        if (telegramRejectDetail(c.action, c.value, r.reason,
                                                                 r.state, detail,
                                                                 sizeof(detail)))
                                            out = String("Operacion rechazada: ") + detail + ".\n";
                                        else
                                            out = String("Operacion rechazada: ") +
                                                  rejectText(r.reason) + ".\n";
                                    }
                                    if (c.action == Action::ResetDisplay && r.ok)
                                        out = "Recuperacion del LCD solicitada.";
                                    else
                                        out += report(r.state, c.action == Action::Status, nullptr,
                                                     debugOn);
                                    if (c.action == Action::Status)
                                        out += String("\n") + beaconStatus();
                                    if (debugToggle > 0)
                                    {
                                        const char* const onText =
                                            "Debug: ACTIVADO. Los informes incluyen el detalle "
                                            "tecnico.\n";
                                        const char* const offText =
                                            "Debug: DESACTIVADO. Los informes vuelven al formato "
                                            "simple.\n";
                                        out = String(debugOn ? onText : offText) + out;
                                    }
                                    else if (debugToggle < 0)
                                        out = "No se pudo guardar la preferencia de debug; "
                                              "sigue como estaba.\n" + out;
                                    if ((c.action == Action::RestartSensorCycle ||
                                         c.action == Action::ResumeStopped) && r.ok)
                                    {
                                        programDialog.reset();
                                        programKeys = RecipeKeys::Main;
                                        out = "Ciclo reanudado: conserva tiempo y paso.\n" + out;
                                    }
                                    if (c.action == Action::Stop && r.ok &&
                                        r.state.phase == Phase::SensorFault)
                                        out = "Reanudacion automatica cancelada. El horno sigue "
                                              "bloqueado por sensor.\n" + out;
                                    if (c.action == Action::ResetSensorFault && r.ok)
                                    {
                                        programDialog.reset();
                                        programKeys = RecipeKeys::Main;
                                        out = "Sensor reconocido: queda PARADO. /iniciar comienza un "
                                              "ciclo NUEVO desde cero.\n" + out;
                                    }
                                    Serial.printf("[TG CMD] accion=%d aceptada=%d\n", (int)c.action,
                                                  r.ok);
                                    if (text == "/start")
                                    {
                                        programDialog.reset();
                                        programKeys = RecipeKeys::Main;
                                    }
                                    sendReply(out.c_str(), true, recipeKeyboard(programKeys));
                                }
                                else
                                    sendReply(
                                        "Sin respuesta del controlador. Consultar Estado antes de "
                                        "repetir.");
                            }
                        }
                        else
                        {
                            Serial.println(
                                "[TG RX] RECHAZADO: fecha fuera de ventana; revisar NTP/RTC");
                            // No ejecutar ninguna orden antigua ni con reloj desfasado.
                            sendReply(
                                "Mensaje fuera de la ventana de tiempo. Reenviar /estado. "
                                "Revisar hora del ESP32 si persiste.",
                                false);
                        }
                    }
                    else
                        Serial.println(
                            "[TG RX] IGNORADO: tipo no admitido o chat/remitente no autorizado");
                }
                // Avisos en RAM: hasta tres intentos, separados por 15 s, sin
                // interferir con el socket de recepcion. No repetir sin limite.
                if (!hasNotice)
                {
                    hasNotice = xQueueReceive(notices, &waiting, 0) == pdTRUE;
                    noticeAttempts = 0;
                }
                if (hasNotice && millis() - lastNoticeTry >= 15000)
                {
                    lastNoticeTry = millis();
                    ++noticeAttempts;
                    if (sendReply(waiting.text, false))
                        hasNotice = false;
                    else if (noticeAttempts >= 3)
                    {
                        Serial.println("[TG] Aviso descartado tras 3 intentos sin confirmacion");
                        hasNotice = false;
                    }
                }
            }
        }
        const uint32_t cycle = cycleStatus.load();
        const uint32_t beaconNow = millis();
        beacon.observe(cycle, beaconNow);
        if (bot && online && !inAP && beacon.due(beaconNow) && time(nullptr) > 1700000000)
        {
            // Una falla de envio conserva el corte del ultimo aviso entregado.
            beacon.attempted(beaconNow);
            Command query{Action::Status, 0, ++seq, beaconNow};
            if (requestControl(query, controlReply) && controlReply.ok &&
                active(controlReply.state.phase) && cycleStatus.load() == cycle)
            {
                const Snapshot& state = controlReply.state;
                if (lastBeaconSerial != state.program.serial)
                {
                    lastBeacon = {};
                    lastBeaconSerial = state.program.serial;
                }
                const String message =
                    String("Aviso periodico\n") + report(state, true, &lastBeacon, debugOn);
                if (cycleStatus.load() == cycle && sendReply(message.c_str(), false))
                    lastBeacon = state.sensorReport.counts;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
}  // namespace
// Crear colas y lanzar tarea de red fijada al nucleo 0.
void networkBegin()
{
    commands = xQueueCreate(8, sizeof(Command));
    replies = xQueueCreate(8, sizeof(Reply));
    notices = xQueueCreate(24, sizeof(Notice));
    portalRequests = xQueueCreate(1, sizeof(bool));
    if (commands && replies && notices && portalRequests)
        xTaskCreatePinnedToCore(task, "horno-net", 12288, nullptr, 1, nullptr, 0);
}

bool networkRead(Command& c)
{
    return commands && xQueueReceive(commands, &c, 0) == pdTRUE;
}

void networkReply(const Reply& r)
{
    if (replies)
        xQueueSend(replies, &r, 0);
}

// Cola acotada: al llenarse, descartar el aviso mas antiguo para conservar el nuevo.
void networkNotice(const char* s)
{
    if (!notices)
        return;
    Notice n{};
    snprintf(n.text, sizeof(n.text), "%s", s);
    if (xQueueSend(notices, &n, 0) != pdTRUE)
    {
        Notice dropped;
        xQueueReceive(notices, &dropped, 0);
        xQueueSend(notices, &n, 0);
    }
}

void networkPortal(bool on)
{
    if (portalRequests)
        xQueueOverwrite(portalRequests, &on);
}

void networkCycleStatus(uint32_t serial, bool active)
{
    // Publicar identidad y fase activa en una sola operación entre núcleos.
    cycleStatus.store((serial << 1) | (active ? 1u : 0u));
}

bool networkConnected()
{
    return connected.load();
}

uint32_t networkStationIP()
{
    return stationIP.load();
}

bool networkAP()
{
    return ap.load();
}

bool networkBotReady()
{
    return botReady.load();
}

// Interfaz del bloqueo OTA: reserva desde control antes de iniciar el horno.
bool networkDebugReports()
{
    return debugReports.load();
}

bool networkReserveStart()
{
    return otaGate.takeControl();
}

void networkReleaseStart()
{
    otaGate.giveControl();
}

bool networkOTAUpdating()
{
    return otaUpdating.load();
}
unsigned networkOTAProgress()
{
    return otaProgress.load();
}
