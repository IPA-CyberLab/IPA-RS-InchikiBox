// Read only a resource file in the per-test directory. Keep the resource
// directory language fixed while varying the optional Translation list.
#include "../ucrtdll/api.h"
#include "../vervolume/image.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API D MsiGetFileVersionW(const W *, W *, D *, W *, D *);
API D MsiGetFileVersionA(const char *, char *, D *, char *, D *);
static const W path[] = L"VersionTest.dll";
static const char name[] = "VersionTest.dll";
static Byte image[1024];
static void emit(const D *languages, D count, int wide, D major) {
    volume_image(image, 0x8664, 0x411, major, 0);
    Byte *record = image + 512 + 112;
    D size = count ? 156 + 4 * count : 92;
    put32(image + 64 + 136 + 20, 112 + size);
    put32(image + 512 + 84, size);
    put16(record, size);
    if (count) {
        put16(record + 92, size - 92);
        put16(record + 124, size - 124);
        put16(record + 126, 4 * count);
        for (D i = 0; i < count; ++i)
            put32(record + 156 + i * 4, languages[i]);
    } else {
        for (D i = 92; i < 160; ++i)
            record[i] = 0;
    }
    H h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(h != (H)-1, 1);
    D n;
    CHECK(WriteFile(h, image, sizeof image, &n, 0) && n == sizeof image, 2);
    CHECK(CloseHandle(h), 3);
    W v[32], l[64];
    char a[32], b[64];
    for (D i = 0; i < COUNT(v); i++)
        v[i] = a[i] = '_';
    for (D i = 0; i < COUNT(l); i++)
        l[i] = b[i] = '_';
    D nv = COUNT(v), nl = COUNT(l);
    if (wide)
        note(MsiGetFileVersionW(path, v, &nv, l, &nl));
    else
        note(MsiGetFileVersionA(name, a, &nv, b, &nl));
    note(nv);
    note(nl);
    D code = 1;
    for (D i = 0; i < COUNT(v); i++)
        code = code * 131 + (wide ? v[i] : (Byte)a[i]);
    note(code);
    for (D i = 0; i < 28; i += 4) {
        D pack = 0;
        for (D j = i; j < i + 4; j++)
            pack = pack * 256 + (wide ? l[j] : (Byte)b[j]);
        note(pack);
    }
    CHECK(DeleteFileW(path), 4);
}
void start(void) {
    static const D neutral[] = {0x04b00000};
    static const D several[] = {0x04b00411, 0x04b00809, 0x04b00409, 0x03a40411, 0x04b00407};
    static const D repeated[] = {0x04b00411, 0x03a40411, 0x04b00411};
    static const D mixed[] = {0x04b00000, 0x04b00409, 0x04b00411};
    emit(0, 0, 1, 12);
    emit(0, 0, 0, 0);
    emit(neutral, 1, 1, 65535);
    emit(several, COUNT(several), 1, 9);
    emit(several, COUNT(several), 0, 11);
    emit(repeated, COUNT(repeated), 0, 32);
    emit(mixed, COUNT(mixed), 1, 100);
    emit(mixed, COUNT(mixed), 0, 200);
    finish();
}
