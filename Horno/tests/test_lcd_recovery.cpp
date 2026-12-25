#include "../LcdRecovery.h"
#include <cassert>
#include <cstdio>

int main()
{
    LcdRecovery recovery;
    recovery.observe(100, true, false, false);
    assert(!recovery.due(500));
    recovery.observe(600, true, true, false);
    assert(!recovery.due(1249) && recovery.due(1250));
    recovery.observe(10600, true, true, true);
    assert(recovery.due(11250));
    recovery.observe(12000, true, true, false);
    recovery.observe(13000, true, true, true);
    assert(!recovery.due(14000));

    recovery.observe(14001, false, false, false);
    recovery.observe(14002, true, true, false);
    recovery.observe(14100, true, true, true);
    assert(!recovery.due(14749) && recovery.due(14750));
    assert(!recovery.due(15000));
    recovery.observe(16000, false, false, false);
    recovery.observe(17000, true, true, true);
    recovery.observe(17100, false, true, false);
    assert(!recovery.due(17749) && recovery.due(17750));
    recovery.observe(18000, false, true, false);   // Sigue el cooldown.
    assert(!recovery.due(19000));
    recovery.observe(19000, false, false, false);  // El ventilador se apaga despues.
    assert(!recovery.due(19649) && recovery.due(19650));
    recovery.observe(20000, true, true, true);
    recovery.observe(20100, false, false, false); // Parar apaga ambas salidas.
    assert(!recovery.due(20749) && recovery.due(20750));
    assert(!recovery.due(21000));

    recovery.observe(0xffffff80u, true, true, false);
    assert(!recovery.due(521) && recovery.due(522));

    LcdRecovery local;
    local.finished(100);
    local.input(15100);
    local.input(15250);
    assert(!local.due(15429) && local.due(15430));
    local.finished(15600);
    assert(!local.due(30600));
    local.input(16000);
    assert(!local.due(30599) && local.due(30600));
    local.finished(30800);
    assert(!local.due(330799));
    local.input(330750);
    assert(!local.due(330928) && local.due(330930));
    local.finished(331100);
    assert(!local.due(331101));

    // Una conmutacion reciente tiene prioridad y comparte la recuperacion.
    local.input(400000);
    local.observe(400100, true, true, false);
    assert(!local.due(400749) && local.due(400750));
    local.finished(400950);
    // Sin recuperacion periodica: el tiempo por si solo nunca la dispara.
    assert(!local.due(415950) && !local.due(700950) && !local.due(10000000));
    local.input(700000);
    assert(!local.due(700179) && local.due(700180));

    LcdRecovery rollover;
    rollover.finished(0xfffff000u);
    rollover.input(11900);
    assert(!rollover.due(12079) && rollover.due(12080));
    rollover.finished(12300);
    assert(!rollover.due(312299) && !rollover.due(312300));
    rollover.input(312000);
    assert(!rollover.due(312179) && rollover.due(312180));

    // Prueba de campo desde 2.0.15: ni 90 s de resistencia activa ni una hora de ciclo
    // disparan una recuperacion; solo el primer ON de cada salida.
    LcdRecovery heating;
    heating.finished(1000);
    heating.observe(1200, true, true, true);
    assert(heating.due(1850));
    heating.finished(2000);
    assert(!heating.due(92000) && !heating.due(302000) && !heating.due(3602000));
    heating.observe(92000, true, true, false); // Pulso normal del SSR: no rearma.
    assert(!heating.due(92001) && !heating.due(92651));
    heating.observe(92001, true, true, true);
    assert(!heating.due(92652));

    puts("PASS LCD recovery coalesces output changes and encoder bursts, rate-limits requests, "
         "never fires on a timer and handles rollover");
}
