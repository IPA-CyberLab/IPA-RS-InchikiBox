#include "../scmaina/dispatch.h"
#include "../scargw/service.h"
static int same(char *p, const char *s) {
    while (*s && *p == *s) {
        ++p;
        ++s;
    }
    return *p == *s;
}
static void main_a(D n, char **a) {
    CHECK(n == 4 && !a[n] && (same(a[0], "S0") || same(a[0], "S1")), 31);
    D i = a[0][1] - '0';
    if (i)
        CHECK(same(a[1], "A") && same(a[2], "\x93\x8c\x8b\x9e") && !*a[3], 32);
    else
        CHECK(same(a[1], "\x90\xe6") && !*a[2] && same(a[3], "two words"), 33);
    Worker *job = jobs + i;
    job->handle = RegisterServiceCtrlHandlerExA(a[0], control, job);
    await_stop(job, 32, i ? 'B' : 'A');
    CHECK(i ? same(a[2], "\x93\x8c\x8b\x9e") : same(a[3], "two words"), 34);
}
void start(void) {
    DispatchA table[] = {{"S1", main_a}, {"S0", main_a}, {0, 0}};
    CHECK(StartServiceCtrlDispatcherA(table), 35);
    mark('X');
    ExitProcess(0);
}
