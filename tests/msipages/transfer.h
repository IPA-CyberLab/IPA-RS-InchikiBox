// Exercise transfer boundaries in one ordinary file. The final two
// versions have equal size and differ only in the final byte.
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
static const W path[] = L"Parts2.dat";
static Byte bytes[LAST_SIZE];
static void observe(int wide, D options, D size) {
    struct {
        Info info;
        D tail;
    } out = {{size, {21, 22, 23, 24}}, 25};
    note(wide ? MsiGetFileHashW(path, options, &out.info)
              : MsiGetFileHashA("Parts2.dat", options, &out.info));
    note(out.info.size);
    for (D i = 0; i < 4; i++)
        note(out.info.parts[i]);
    CHECK(out.tail == 25, 6);
}
void start(void) {
    static const D lengths[] = {LENGTHS};
    for (D j = 0; j < COUNT(bytes); j++)
        bytes[j] = (Byte)(j * 37 + (j >> 6) + 7);
    for (D i = 0; i < COUNT(lengths); i++) {
        if (i + 1 == COUNT(lengths))
            bytes[COUNT(bytes) - 1] ^= 1;
        H h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
        CHECK(h != (H)-1, 1);
        D n = 0;
        CHECK(WriteFile(h, bytes, lengths[i], &n, 0) && n == lengths[i], 2);
        CHECK(CloseHandle(h), 3);
        observe(i & 1, 0, 20);
        CHECK(DeleteFileW(path), 4);
    }
    finish();
}
