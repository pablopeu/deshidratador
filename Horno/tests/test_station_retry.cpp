#include "../StationRetry.h"
#include <cassert>
#include <cstdio>
int main()
{
    StationRetry r(30000, 0);
    assert(!r.due(0, false, false));
    assert(!r.due(29999, false, false));
    assert(r.due(30000, false, false));
    assert(!r.due(30001, false, false));
    assert(r.due(60000, false, false));
    puts("PASS STA retry interval and startup grace");
    assert(!r.due(70000, true, false));
    assert(!r.due(99999, false, false));
    assert(r.due(100000, false, false));
    assert(!r.due(130000, true, false));
    puts("PASS STA recovery resets retry timer");
    assert(!r.due(180000, false, true));
    assert(!r.due(300000, false, true));
    assert(!r.due(329999, false, false));
    assert(r.due(330000, false, false));
    puts("PASS no STA retry inside manual AP");
    StationRetry roll(30000, 0xfffffff0u);
    assert(!roll.due(29983, false, false));
    assert(roll.due(29984, false, false));
    puts("PASS STA retry across millis rollover");
}
