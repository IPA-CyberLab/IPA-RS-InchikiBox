// Compare fixed and display versions, translation order, short outputs
// and optional fields. Each byte recorded is a decimal digit, punctuation,
// NUL or the initial underscore. The input paths never leave this process.
#include "../ucrtdll/api.h"
API D GetModuleFileNameW(H, W *, D);
API D GetModuleFileNameA(H, char *, D);
API D MsiGetFileVersionW(const W *, W *, D *, W *, D *);
API D MsiGetFileVersionA(const char *, char *, D *, char *, D *);
static W path[260], v[48], l[48];
static char name[260], version[48], lang[48];
static void sample(int wide, D nv, D nl, int full, int missing) {
    for (D i = 0; i < COUNT(v); i++)
        v[i] = l[i] = version[i] = lang[i] = '_';
    int wantv = nv != ~0u, wantl = nl != ~0u;
    if (wide)
        note(MsiGetFileVersionW(missing ? L"absent.exe" : path, wantv ? v : 0, wantv ? &nv : 0,
                                wantl ? l : 0, wantl ? &nl : 0));
    else
        note(MsiGetFileVersionA(missing ? "absent.exe" : name, wantv ? version : 0, wantv ? &nv : 0,
                                wantl ? lang : 0, wantl ? &nl : 0));
    note(nv);
    note(nl);
    for (D i = 0; i < (full ? 16u : 8u); i += 4) {
        D a = 0, b = 0;
        for (D j = i; j < i + 4; j++) {
            D x = wide ? v[j] : (Byte)version[j], y = wide ? l[j] : (Byte)lang[j];
            CHECK(x <= 127 && y <= 127, 3);
            a = a * 256 + x;
            b = b * 256 + y;
        }
        note(a);
        note(b);
    }
}
void start(void) {
    D n = GetModuleFileNameW(0, path, COUNT(path));
    CHECK(n && n < COUNT(path), 1);
    n = GetModuleFileNameA(0, name, COUNT(name));
    CHECK(n && n < COUNT(name), 2);
    sample(1, 48, 48, 1, 0);
    sample(0, 48, 48, 1, 0);
    sample(1, 5, 48, 0, 0);
    sample(1, 48, 4, 0, 0);
    sample(1, 1, 1, 0, 0);
    sample(0, 5, 4, 0, 0);
    sample(1, 0, 0, 0, 0);
    sample(0, 0, 0, 0, 0);
    sample(1, 12, ~0u, 0, 0);
    sample(0, ~0u, 48, 0, 0);
    sample(1, 48, 48, 0, 1);
    sample(0, 48, 48, 0, 1);
    finish();
}
