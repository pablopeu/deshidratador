#include "../OtaGate.h"
#include <cassert>  // C++ standard library
#include <iostream>  // C++ standard library
#include <thread>  // C++ standard library
#include <atomic>  // C++ standard library
int main()
{
    OtaGate gate;
    assert(!gate.takeOta());  // boot or recovered active cycle
    gate.giveControl();
    assert(gate.takeControl());
    assert(!gate.takeOta());
    gate.giveOta();  // wrong owner cannot unlock an active cycle
    assert(!gate.takeOta());
    gate.giveControl();
    assert(gate.takeOta());
    assert(!gate.takeControl());
    gate.giveControl();  // repeated idle reconcile cannot unlock OTA
    assert(!gate.takeControl());
    gate.giveOta();
    assert(gate.takeControl());
    gate.giveControl();
    std::cout << "PASS: boot, cycle, OTA, wrong-owner release, retry\n";
    // Dos hilos compiten por el mismo bloqueo: nunca deben ingresar simultaneamente.
    std::atomic<int> inside{0};
    auto control = [&]
    {
        for (int i = 0; i < 100000; i++)
            if (gate.takeControl())
            {
                assert(inside.fetch_add(1) == 0);
                assert(inside.fetch_sub(1) == 1);
                gate.giveControl();
            }
    };
    auto ota = [&]
    {
        for (int i = 0; i < 100000; i++)
            if (gate.takeOta())
            {
                assert(inside.fetch_add(1) == 0);
                assert(inside.fetch_sub(1) == 1);
                gate.giveOta();
            }
    };
    std::thread a(control), b(ota);
    a.join();
    b.join();
    assert(gate.takeControl());
    gate.giveControl();
    std::cout << "PASS: concurrent OTA/control reservations (100000 attempts per thread)\n";
}
