// Ordinary mode does not create or modify any Windows class registration.
#include "../msipkg/output.h"
typedef struct {
    D first;
    W mid, last;
    B tail[8];
} Id;
_Static_assert(sizeof(Id) == 16, "GUID extent");
API D CLSIDFromProgID(const W *, Id *);
API D CLSIDFromString(const W *, Id *);
API D IIDFromString(const W *, Id *);
API D StringFromCLSID(const Id *, W **);
API D StringFromIID(const Id *, W **);
API D StringFromGUID2(const Id *, W *, int);
API void CoTaskMemFree(void *);
API D RegCreateKeyExW(Q, const W *, D, void *, D, D, void *, Q *, D *);
API D RegSetValueExW(Q, const W *, D, D, const void *, D);
API D RegCloseKey(Q);
static const W input[] = L"{A05E2A1C-1b2c-3d4e-8f90-AABBCCDDeeff}";
static const W upper[] = L"{A05E2A1C-1B2C-3D4E-8F90-AABBCCDDEEFF}";
static void local(void) {
    Id id;
    Q h = 0;
    D how = 0;
    const W *prog = L"Inchiki.IdTest";
    CHECK(CLSIDFromProgID(prog, &id) == 0x80040151, 12);
    CHECK(!RegCreateKeyExW(0xffffffff80000001ull, L"Software\\Classes\\Inchiki.IdTest\\CLSID", 0, 0,
                           0, 3, 0, &h, &how),
          13);
    CHECK(!RegSetValueExW(h, 0, 0, 1, input, sizeof input), 14);
    for (D i = 0; i < 70; i++) {
        CHECK(!CLSIDFromProgID(L"inchiki.idtest", &id) && id.first == 0xa05e2a1c, 15);
        CHECK(!CLSIDFromString(prog, &id) && id.last == 0x3d4e, 16);
    }
    CHECK(!RegSetValueExW(h, 0, 0, 1, L"{bad}", 12), 17);
    CHECK(CLSIDFromProgID(prog, &id) == 0x800401f3, 18);
    CHECK(!RegCloseKey(h), 19);
    CHECK(CLSIDFromProgID(L"Shell.Application\\CLSID", &id) == 0x800401f3, 20);
}
void start(void) {
    Id id;
    CHECK(!CLSIDFromString(input, &id) && id.first == 0xa05e2a1c && id.mid == 0x1b2c &&
              id.last == 0x3d4e && id.tail[0] == 0x8f && id.tail[7] == 0xff,
          1);
    W text[40], *out = 0;
    CHECK(!StringFromGUID2(&id, text, 38), 2);
    CHECK(StringFromGUID2(&id, text, 39) == 39 && same(text, upper), 3);
    CHECK(!StringFromCLSID(&id, &out) && same(out, upper), 4);
    CoTaskMemFree(out);
    CHECK(!IIDFromString(input, &id) && !StringFromIID(&id, &out) && same(out, upper), 5);
    CoTaskMemFree(out);
    CHECK(!CLSIDFromString(0, &id) && !id.first && !id.mid && !id.last && !id.tail[7], 6);
    CHECK(!IIDFromString(0, &id) && !id.first, 7);
    append("bad=");
    number(IIDFromString(L"{G05E2A1C-1B2C-3D4E-8F90-AABBCCDDEEFF}", &id));
    D status = CLSIDFromProgID(L"Shell.Application", &id);
    append(" shell=");
    number(status);
    if (!status) {
        CHECK(StringFromGUID2(&id, text, 40) == 39, 8);
        append(" id=");
        for (D i = 0; i < 38; i++) {
            CHECK(text[i] && text[i] < 128, 9);
            char c[2] = {(char)text[i], 0};
            append(c);
        }
    }
    if (private_profile())
        local();
    finish(0);
}
