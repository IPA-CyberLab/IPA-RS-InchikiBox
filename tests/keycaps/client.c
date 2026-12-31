// Observe lengths and the visible result for positive capacities.
// The separate private keyround probe checks output boundaries.
#include "../keyconvert/api.h"
API int GetKeyNameTextW(U, W *, int);
API int GetKeyNameTextA(U, char *, int);
void start(void) {
    U flags = 0x0e0001; // Backspace
    for (U cap = 1; cap <= 11; cap++) {
        W w[12];
        char a[12];
        for (U i = 0; i < 12; i++)
            a[i] = w[i] = 35;
        SetLastError(42);
        int n = GetKeyNameTextW(flags, w, cap);
        U ew = GetLastError();
        SetLastError(42);
        int m = GetKeyNameTextA(flags, a, cap);
        U ea = GetLastError();
        CHECK(n >= 0 && n <= 11 && m >= 0 && m <= 11, 2);
        field(n);
        field(ew);
        field(w[0]);
        field(w[cap - 1]);
        field(m);
        field(ea);
        field((B)a[0]);
        field((B)a[cap - 1]);
    }
    for (U i = 0; i < 12; i++) {
        U scan = i == 11 ? 0x76 : 0x64 + i;
        W w[32];
        char a[32];
        field(GetKeyNameTextW(scan << 16, w, 32));
        field(GetKeyNameTextA(scan << 16, a, 32));
    }
    finish(0);
}
