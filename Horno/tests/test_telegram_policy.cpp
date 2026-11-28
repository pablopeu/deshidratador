#include "../TelegramPolicy.h"
#include <cassert>
#include <cstdio>
int main()
{
    assert(telegramAuthorized(5000000000LL, 5000000000LL, 5000000000LL));
    assert(!telegramAuthorized(12, 12, 13));
    assert(!telegramAuthorized(12, -12, 12));
    assert(!telegramAuthorized(0, 0, 0));
    puts("PASS Telegram private chat authorization, 64-bit IDs");
    const int64_t now = 1800000000LL;
    assert(telegramFresh(now, now));
    assert(telegramFresh(now, now - 90));
    assert(telegramFresh(now, now + 10));
    assert(!telegramFresh(now, now - 91));
    assert(!telegramFresh(now, now + 11));
    assert(!telegramFresh(now, now - 10800));
    assert(!telegramFresh(now, 0));
    puts("PASS Telegram freshness policy and UTC offset rejection");
}
