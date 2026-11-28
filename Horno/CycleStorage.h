#pragma once
#include "Oven.h"
#include <string.h>  // C/C++ standard library

constexpr char CYCLE_KEY[] = "cycle";
enum class CycleSource
{
    Canonical,
    DebugLegacy,
    Legacy,
    Defaults
};
struct CycleLoad
{
    bool ok = false;
    CycleSource source = CycleSource::Defaults;
    bool stoppedLegacy = false;
    Record record{};
};

// Storage implementa isKey/getBytesLength/getBytes/putBytes (Preferences o doble nativo).
// La existencia se consulta aparte del tamano: una clave vacia tambien esta corrupta.
template <typename Storage>
bool readCycleRecord(Storage& storage, const char* key, Record& r, int minTemp = cfg::MIN_TEMP)
{
    return storage.getBytesLength(key) == sizeof(r) &&
           storage.getBytes(key, &r, sizeof(r)) == sizeof(r) && validRecord(r, minTemp);
}

template <typename Storage>
bool writeCycleRecord(Storage& storage, const Record& r)
{
    Record check{};
    return validRecord(r) && storage.putBytes(CYCLE_KEY, &r, sizeof(r)) == sizeof(r) &&
           readCycleRecord(storage, CYCLE_KEY, check) && memcmp(&r, &check, sizeof(r)) == 0;
}

template <typename Storage>
CycleLoad loadCycle(Storage& storage)
{
    CycleLoad result;
    if (storage.isKey(CYCLE_KEY))
    {
        result.source = CycleSource::Canonical;
        result.ok = readCycleRecord(storage, CYCLE_KEY, result.record);
        return result;  // Nunca recuperar una version antigua si cycle esta corrupto.
    }
    const char* key = nullptr;
    int minTemp = cfg::MIN_TEMP;
    if (storage.isKey("record-debug"))
    {
        result.source = CycleSource::DebugLegacy;
        key = "record-debug";
    }
    else if (storage.isKey("record"))
    {
        result.source = CycleSource::Legacy;
        key = "record";
        minTemp = 40;  // Limite historico de este registro; no del firmware actual.
    }
    if (key)
    {
        if (!readCycleRecord(storage, key, result.record, minTemp))
            return result;
        if (result.source == CycleSource::Legacy && active((Phase)result.record.phase))
        {
            result.stoppedLegacy = true;
            result.record.phase = (uint32_t)Phase::Idle;
            result.record.elapsedMs = 0;
            result.record.hash = recordHash(result.record);
        }
    }
    else
    {
        Oven defaults;
        result.record = defaults.record(0);
    }
    // Escritura y lectura comprobadas antes de devolver permiso de restauracion.
    // No borrar ninguno de los registros legados, incluso al terminar con exito.
    result.ok = writeCycleRecord(storage, result.record);
    return result;
}

enum class CycleReset
{
    PowerOn,
    Brownout,
    External,
    Software,
    Watchdog,
    Panic,
    Other
};

inline bool recoveryBlocked(Phase phase, CycleReset reason, bool watchdogOK)
{
    // ArduinoOTA reinicia por software al terminar. Una aplicacion nueva conserva
    // exactamente el mismo registro; actualizar no equivale a una falla del ciclo.
    const bool permitted = reason == CycleReset::PowerOn || reason == CycleReset::Brownout ||
                           reason == CycleReset::External || reason == CycleReset::Software;
    return !watchdogOK || (active(phase) && !permitted);
}
