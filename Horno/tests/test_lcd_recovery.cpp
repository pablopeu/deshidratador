#include "../LcdRecovery.h"
#include <cassert>
#include <cstdio>

int main()
{
    LcdRecovery recovery;
    recovery.observe(100, true, false, false);
    assert(!recovery.due(500));
    recovery.observe(600, true, true, false);
    assert(!recovery.due(899) && recovery.due(900));
    recovery.observe(10600, true, true, true);
    assert(recovery.due(10900));
    recovery.observe(12000, true, true, false);
    recovery.observe(13000, true, true, true);
    assert(!recovery.due(14000));

    recovery.observe(14001, false, false, false);
    recovery.observe(14002, true, true, false);
    recovery.observe(14100, true, true, true);
    assert(!recovery.due(14399) && recovery.due(14400));
    assert(!recovery.due(15000));
    recovery.observe(16000, false, false, false);
    recovery.observe(17000, true, true, true);
    recovery.observe(17100, false, true, false);
    assert(!recovery.due(18000));

    recovery.observe(0xffffff80u, true, true, false);
    assert(!recovery.due(171) && recovery.due(172));
    puts("PASS LCD reset follows first energizing edges, coalesces, cancels and handles rollover");
}
