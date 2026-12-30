// Filter every product lookup by a private test ID or malformed text.
// Never request an installation or enumerate a reference machine.
#include "../ucrtdll/api.h"
#include "open.h"
API D MsiCreateRecord(D);
static void absent(const char *s) {
    W code[64];
    D i = 0;
    do {
        CHECK(i < COUNT(code), 1);
        code[i] = (Byte)s[i];
    } while (s[i++]);
    for (D wide = 0; wide < 2; wide++) {
        D product = 0x778899;
        D rc = wide ? MsiOpenProductW(code, &product) : MsiOpenProductA(s, &product);
        note(rc);
        note(product == 0x778899);
        note(!product);
        if (!rc)
            CHECK(!MsiCloseHandle(product), 2);
    }
}
static void property(D handle) {
    for (D wide = 0; wide < 2; wide++) {
        W w[8] = {'#'};
        char a[8] = {'#'};
        D n = 8;
        note(wide ? MsiGetProductPropertyW(handle, L"ProductName", w, &n)
                  : MsiGetProductPropertyA(handle, "ProductName", a, &n));
        note(n);
        note(w[0] == '#' && a[0] == '#');
        note(!w[0] || !a[0]);
        n = 0;
        note(wide ? MsiGetProductPropertyW(handle, L"ProductName", 0, &n)
                  : MsiGetProductPropertyA(handle, "ProductName", 0, &n));
        note(n);
        note(wide ? MsiGetProductPropertyW(handle, L"ProductName", 0, 0)
                  : MsiGetProductPropertyA(handle, "ProductName", 0, 0));
    }
}
void start(void) {
    CHECK(CoInitializeEx(0, 0) <= 1, 3);
    absent("{B14D613C-6988-47D0-A049-5032302966CF}");
    absent("{3b3eb349-a61a-442d-9880-6d120f3621ed}");
    absent("B14D613C-6988-47D0-A049-5032302966CF");
    absent("{B14D613C-6988-47D0-A049-5032302966CZ}");
    absent("{bad}");
    absent("bad");
    absent("");
    property(0);
    D record = MsiCreateRecord(1);
    CHECK(record, 4);
    property(record);
    CHECK(!MsiCloseHandle(record), 5);
    property(record);
    CoUninitialize();
    finish();
}
