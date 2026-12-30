#include "command.h"
API const W *GetCommandLineW(void);
API const char *GetCommandLineA(void);
static void verify_line(void) {
    static const W wide[] = SERVICE_LINE_W;
    static const char ansi[] = SERVICE_LINE_A;
    const W *w = GetCommandLineW();
    const char *a = GetCommandLineA();
    CHECK(w && a, 38);
    for (D i = 0; i < sizeof(wide) / sizeof(W); i++)
        CHECK(w[i] == wide[i], 39);
    for (D i = 0; i < sizeof(ansi); i++)
        CHECK(a[i] == ansi[i], 40);
    mark('L');
}
