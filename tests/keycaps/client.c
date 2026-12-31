// Use fully allocated buffers even for the zero capacity query.
#include "../keyconvert/api.h"
API int GetKeyNameTextW(U, W *, int);
API int GetKeyNameTextA(U, char *, int);
void start(void) {
    U flags = 0x0e0001; // Backspace
    for (U cap = 0; cap <= 11; cap++) {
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
        CHECK(w[cap] == 35 && a[cap] == 35, 3);
        field(n);
        field(ew);
        field(w[0]);
        field(w[n]);
        field(m);
        field(ea);
        field((B)a[0]);
        field((B)a[m]);
    }
    finish(0);
}
