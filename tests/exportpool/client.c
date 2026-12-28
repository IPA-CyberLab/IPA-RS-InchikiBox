#include "../msipkg/output.h"
API Q LoadLibraryA(const char *);
API D FreeLibrary(Q);
API D GetLastError(void);
typedef D (*Slot)(D);
API Slot GetProcAddress(Q, const char *);
void start(void) {
    D total = 0;
    for (D round = 0; round < 2; round++) {
        Q dll = LoadLibraryA("IBMany.dll");
        CHECK(dll, 10);
        char name[] = "Slot00";
        for (D j = 0; j < 72; j++) {
            D i = round ? 71 - j : j;
            name[4] = '0' + i / 10;
            name[5] = '0' + i % 10;
            Slot address = GetProcAddress(dll, name);
            CHECK(address && address == GetProcAddress(dll, (const char *)(Q)(i + 1)), 11);
            D value = address(i);
            CHECK(value == 2 * i + 9, 12);
            total += value;
        }
        CHECK(!GetProcAddress(dll, "Slot72") && GetLastError() == 127, 13);
        CHECK(!GetProcAddress(dll, (const char *)73) && GetLastError() == 127, 14);
        CHECK(FreeLibrary(dll), 15);
    }
    append("exports=72 total=");
    number(total);
    finish(0);
}
