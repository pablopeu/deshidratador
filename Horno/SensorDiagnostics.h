#pragma once
#include <math.h>  // Biblioteca estandar C++
#include <stdint.h>  // Biblioteca estandar C++
#include <string.h>  // Biblioteca estandar C++

enum class SensorIssue : uint8_t
{
    None, NoPresence, Address, Empty, Crc, Expired, OutOfRange, ResetPattern, PowerPattern,
    Unknown, ConversionPresence, BeforeReadPresence, AfterReadPresence, Count
};

inline const char* sensorIssueText(SensorIssue issue)
{
    switch (issue)
    {
        case SensorIssue::NoPresence: return "bus sin respuesta";
        case SensorIssue::Address: return "sonda no identificada";
        case SensorIssue::Empty: return "respuesta en ceros";
        case SensorIssue::Crc: return "CRC incorrecto";
        case SensorIssue::Expired: return "lectura vencida";
        case SensorIssue::OutOfRange: return "lectura fuera de rango";
        case SensorIssue::ResetPattern: return "patron de reinicio de sonda";
        case SensorIssue::PowerPattern: return "patron de alimentacion insuficiente";
        case SensorIssue::ConversionPresence: return "sin presencia al pedir conversion";
        case SensorIssue::BeforeReadPresence: return "sin presencia antes de leer";
        case SensorIssue::AfterReadPresence: return "sin presencia despues de leer";
        default: return "causa sin clasificar";
    }
}

struct SensorReading
{
    float temperature;
    SensorIssue issue = SensorIssue::None;
    bool crcRecovered = false;
};

inline bool validSensorTemperature(float t)
{
    return isfinite(t) && t >= -30.0f && t <= 125.0f;
}

// La ROM se selecciona en setup y se conserva hasta apagar el controlador.
class SensorReader
{
    uint8_t address[8]{};
    bool identified = false;

public:
    void bind(const uint8_t (&rom)[8])
    {
        if (identified)
            return;
        memcpy(address, rom, sizeof(address));
        identified = true;
    }

    const uint8_t* rom() const { return identified ? address : nullptr; }

    template <typename Read>
    SensorReading read(Read readScratchpad) const
    {
        if (!identified)
            return {NAN, SensorIssue::Address};
        const auto reading = readScratchpad(address);
        if (reading.issue == SensorIssue::Crc)
        {
            const auto retry = readScratchpad(address);
            if (retry.issue == SensorIssue::None)
                return {retry.temperature, SensorIssue::None, true};
        }
        return reading;
    }
};

// El llamador comprueba la presencia y el CRC con la biblioteca OneWire.
inline SensorReading decodeDs18b20(const uint8_t (&data)[9], bool crcOK)
{
    bool nonzero = false;
    for (uint8_t byte : data)
        nonzero |= byte != 0;
    if (!nonzero)
        return {NAN, SensorIssue::Empty};
    if (!crcOK)
        return {NAN, SensorIssue::Crc};
    // Mismos patrones que reconoce la versión fijada de DallasTemperature.
    const int raw = (int(data[1]) << 8) | data[0];
    if (raw == 0x0550 && data[6] == 0x0c)
        return {NAN, SensorIssue::ResetPattern};
    if (raw == 0x07ff)
        return {NAN, SensorIssue::PowerPattern};
    return {(raw < 0x8000 ? raw : raw - 0x10000) / 16.0f};
}

template <typename Bus>
bool requestSensorConversion(Bus& bus, const uint8_t* address, bool powered)
{
    if (!bus.reset())
        return false;
    bus.select(address);
    bus.write(0x44, powered);  // Convert T.
    return true;
}

template <typename Bus>
SensorReading readDs18b20(Bus& bus, const uint8_t* address)
{
    if (!bus.reset())
        return {NAN, SensorIssue::BeforeReadPresence};
    bus.select(address);
    bus.write(0xbe);  // Read Scratchpad.
    uint8_t data[9];
    for (auto& byte : data)
        byte = bus.read();
    if (!bus.reset())
        return {NAN, SensorIssue::AfterReadPresence};
    return decodeDs18b20(data, bus.crc8(data, 8) == data[8]);
}
