// Observe the four DWORDs in MSIFILEHASHINFO. The fixture creates and
// deletes one private ordinary file. It never opens a product or database.
#include "../ucrtdll/api.h"
typedef struct {
    D size, parts[4];
} Info;
_Static_assert(sizeof(Info) == 20, "MSIFILEHASHINFO");
API D MsiGetFileHashW(const W *, D, Info *);
API D MsiGetFileHashA(const char *, D, Info *);
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
static const W path[] = L"Parts.dat";
static Byte bytes[4096];
static void observe(int wide, D options, D size) {
    struct {
        Info info;
        D tail;
    } out = {{size, {21, 22, 23, 24}}, 25};
    note(wide ? MsiGetFileHashW(path, options, &out.info)
              : MsiGetFileHashA("Parts.dat", options, &out.info));
    note(out.info.size);
    for (D i = 0; i < 4; i++)
        note(out.info.parts[i]);
    CHECK(out.tail == 25, 6);
}
void start(void) {
    for (D i = 0; i < COUNT(bytes); i++)
        bytes[i] = (Byte)(i * 17 + 31);
    bytes[0] = 'a';
    bytes[1] = 'b';
    bytes[2] = 'c';
    observe(1, 0, 20);
    static const D lengths[] = {0, 3, 55, 56, 63, 64, 65, 256, 4096};
    for (D i = 0; i < COUNT(lengths); i++) {
        H h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
        CHECK(h != (H)-1, 1);
        D n = 0;
        CHECK(WriteFile(h, bytes, lengths[i], &n, 0) && n == lengths[i], 2);
        if (i == 1)
            observe(1, 0, 20);
        CHECK(CloseHandle(h), 3);
        observe(i & 1, 0, 20);
        if (i == 1) {
            observe(0, 0, 20);
            observe(0, 1, 20);
            observe(1, 0, 16);
            observe(1, 0, 24);
        }
        CHECK(DeleteFileW(path), 4);
    }
    finish();
}
