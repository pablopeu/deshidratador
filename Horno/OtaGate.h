#pragma once
#include <atomic>  // C++ standard library
#include <stdint.h>  // C standard library
// Mutually exclusive ownership: the control task owns Control for a live cycle;
// the network task owns Ota across each complete ArduinoOTA.handle() call.
class OtaGate
{
    enum : uint8_t
    {
        Free,
        Control,
        Ota
    };
    // Arranca reservado por Control para proteger la restauracion de un ciclo activo.
    std::atomic<uint8_t> owner{Control};
    // Compare-and-swap: solo Free puede pasar a otro propietario.
    bool take(uint8_t next)
    {
        uint8_t expected = Free;
        return owner.compare_exchange_strong(expected, next);
    }

    // Liberar solo si coincide el propietario. Una liberacion tardia no desbloquea al otro
    // nucleo.
    void give(uint8_t current)
    {
        owner.compare_exchange_strong(current, Free);
    }

   public:
    bool takeControl()
    {
        return take(Control);
    }

    void giveControl()
    {
        give(Control);
    }

    bool takeOta()
    {
        return take(Ota);
    }

    void giveOta()
    {
        give(Ota);
    }
};
