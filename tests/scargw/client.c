#include "../services/winsvc.h"
#include "service.h"
static int same(W *p, const W *s) {
    while (*s && *p == *s) {
        ++p;
        ++s;
    }
    return *p == *s;
}
static void main_w(D n, W **args) {
    CHECK((n == 4 || n == 17) && !args[n] && same(args[0], L"Wide"), 21);
    if (n == 4) {
        CHECK(same(args[1], L"A") && same(args[2], L"東京") && !*args[3], 22);
    } else {
        CHECK(same(args[1], L"東京") && !*args[2] && same(args[3], L"two words"), 23);
        CHECK(same(args[4], L"\xd83d\xde80") && !args[5][995], 24);
        for (D i = 0; i < 995; ++i)
            CHECK(args[5][i] == 'X', 25);
        for (D i = 6; i < n; ++i)
            CHECK(!*args[i], 26);
    }
    jobs->handle = RegisterServiceCtrlHandlerExW(args[0], control, jobs);
    await_stop(jobs, 16, n == 4 ? 'A' : 'W');
    CHECK(n == 4 ? same(args[2], L"東京") : args[5][0] == 'X', 27);
}
void start(void) {
    Dispatch table[] = {{L"Wide", main_w}, {0, 0}};
    CHECK(StartServiceCtrlDispatcherW(table), 28);
    mark('X');
    ExitProcess(0);
}
