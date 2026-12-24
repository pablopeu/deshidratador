#pragma once
#include "SsrControl.h"
#include "ProgramStorage.h"

// Dos bancos y marcador de commit. Un banco en preparacion nunca reemplaza al activo.
constexpr char CONTROL_HEAD[] = "control-head";
constexpr const char* CONTROL_BANKS[] = {"control-a", "control-b"};
constexpr unsigned CONTROL_BYTES = 40, CONTROL_HEAD_BYTES = 24;

struct StoredControl
{
    ControlSettings settings;
    uint32_t generation = 0, bank = 0;
};

template <class Storage>
bool loadControl(Storage& storage, StoredControl& control)
{
    control = StoredControl{};
    if (!storage.isKey(CONTROL_HEAD))
        return true;  // Sin commit: ninguna calibracion; los bancos sueltos son preparacion.
    uint8_t head[CONTROL_HEAD_BYTES]{}, bytes[CONTROL_BYTES]{};
    unsigned offset = 0;
    if (storage.getBytesLength(CONTROL_HEAD) != sizeof(head) ||
        storage.getBytes(CONTROL_HEAD, head, sizeof(head)) != sizeof(head) ||
        binaryGet(head, offset) != 0x48435001u || binaryGet(head, offset) != 1 ||
        binaryGet(head, offset) != sizeof(head))
        return false;
    control.bank = binaryGet(head, offset);
    control.generation = binaryGet(head, offset);
    if (binaryGet(head, offset) != binaryHash(head, sizeof(head) - 4) ||
        control.bank > 1 || !control.generation)
        return false;
    const char* key = CONTROL_BANKS[control.bank];
    if (storage.getBytesLength(key) != sizeof(bytes) ||
        storage.getBytes(key, bytes, sizeof(bytes)) != sizeof(bytes))
        return false;
    offset = 0;
    if (binaryGet(bytes, offset) != 0x48434301u || binaryGet(bytes, offset) != 1 ||
        binaryGet(bytes, offset) != sizeof(bytes) ||
        binaryGet(bytes, offset) != control.generation)
        return false;
    control.settings.mode = (ControlMode)binaryGet(bytes, offset);
    control.settings.kuMilli = binaryGet(bytes, offset);
    control.settings.periodMs = binaryGet(bytes, offset);
    control.settings.temperature = binaryGet(bytes, offset);
    if (binaryGet(bytes, offset) != 1)
        return false;  // Metodo de sintonizacion Tyreus-Luyben v1.
    return binaryGet(bytes, offset) == binaryHash(bytes, sizeof(bytes) - 4) &&
           control.settings.valid();
}

template <class Storage>
bool writeControl(Storage& storage, const ControlSettings& settings)
{
    StoredControl previous;
    if (!settings.valid() || !loadControl(storage, previous) || previous.generation == UINT32_MAX)
        return false;
    const uint32_t generation = previous.generation + 1;
    const uint32_t bank = previous.generation ? 1 - previous.bank : 0;
    uint8_t bytes[CONTROL_BYTES]{}, head[CONTROL_HEAD_BYTES]{};
    unsigned offset = 0;
    const uint32_t fields[] = {0x48434301u, 1u, CONTROL_BYTES, generation, (uint32_t)settings.mode,
                               settings.kuMilli, settings.periodMs, settings.temperature, 1u};
    for (uint32_t word : fields)
        binaryPut(bytes, offset, word);
    binaryPut(bytes, offset, binaryHash(bytes, sizeof(bytes) - 4));
    if (!verifiedBlob(storage, CONTROL_BANKS[bank], bytes))
        return false;
    offset = 0;
    const uint32_t marker[] = {0x48435001u, 1u, CONTROL_HEAD_BYTES, bank, generation};
    for (uint32_t word : marker)
        binaryPut(head, offset, word);
    binaryPut(head, offset, binaryHash(head, sizeof(head) - 4));
    if (!verifiedBlob(storage, CONTROL_HEAD, head))
        return false;
    StoredControl check;
    return loadControl(storage, check) && check.generation == generation &&
           sameControl(settings, check.settings);
}
