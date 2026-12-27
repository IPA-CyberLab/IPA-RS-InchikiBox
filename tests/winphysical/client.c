// Report sizing and API relationships only. Directory membership, names
// and domain names are deliberately absent from the output.
#include "../windirs/api.h"
static W wide[520], netbios[520];
static char ansi[520];
void start(void) {
    U cap = COUNT(netbios);
    CHECK(GetComputerNameW(netbios, &cap), 1);
    for (U type = 0; type < 8; ++type) {
        U n = 0, a = 0;
        OBS(GetComputerNameExW(type, 0, &n) != 0);
        OBS(GetComputerNameExA(type, 0, &a) != 0);
        CHECK(n && n < 512 && a && a < 512, 2);
        wide[n] = ansi[a] = 81;
        U wn = n, an = a;
        note(GetComputerNameExW(type, wide, &n) != 0);
        note(wlen(wide) == n && n + 1 == wn && wide[wn] == 81);
        note(GetComputerNameExA(type, ansi, &a) != 0);
        note(alen(ansi) == a && a + 1 == an && ansi[an] == 81);
        if (!(type & 3))
            note(same16(netbios, wide));
    }
    U n = 512;
    wide[0] = 82;
    OBS(GetComputerNameExW(8, wide, &n) != 0);
    note(n == 512 && wide[0] == 82);
    n = 512;
    ansi[0] = 82;
    OBS(GetComputerNameExA(~0u, ansi, &n) != 0);
    note(n == 512 && ansi[0] == 82);
    done();
}
