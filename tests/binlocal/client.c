// Layout-only data, never loaded or executed. Exercise both optional-header
// widths, including a PE signature beyond the first transfer.
#include "../binquery/api.h"
static unsigned char image[5120];
static const W file[] = L"形式.dat";
static const char ansi[] = "\x8c\x60\x8e\xae.dat";
static void store(U offset, U value, U n) {
    for (U i = 0; i < n; ++i)
        image[offset + i] = (unsigned char)(value >> (i * 8));
}
static U header(U pe, U machine, U plus, U flags) {
    for (U i = 0; i < COUNT(image); ++i)
        image[i] = 0;
    U o = pe + 24, size = plus ? 240 : 224, s = o + size;
    U headers = (s + 40 + 511) & ~511u, section = (headers + 4095) & ~4095u;
    store(0, 0x5a4d, 2);
    store(60, pe, 4);
    store(pe, 0x4550, 4);
    store(pe + 4, machine, 2);
    store(pe + 6, 1, 2);
    store(pe + 20, size, 2);
    store(pe + 22, flags, 2);
    store(o, plus ? 0x20b : 0x10b, 2);
    store(o + 32, 4096, 4);
    store(o + 36, 512, 4);
    store(o + 56, section + 4096, 4);
    store(o + 60, headers, 4);
    store(o + 68, 3, 2);
    store(s + 8, 32, 4);
    store(s + 12, section, 4);
    store(s + 16, 512, 4);
    store(s + 20, headers, 4);
    return s;
}
static void probe(U length, int exclusive) {
    H h = CreateFileW(file, 0x40000000, 0, 0, 2, 0, 0);
    U written;
    CHECK(h != (H)-1 && WriteFile(h, image, length, &written, 0) && written == length, 1);
    if (!exclusive)
        CHECK(CloseHandle(h), 2);
    classify(file, ansi);
    if (exclusive)
        CHECK(CloseHandle(h), 3);
    CHECK(DeleteFileW(file), 4);
}
void start(void) {
    U before, after;
    CHECK(GetProcessHandleCount(GetCurrentProcess(), &before), 5);
    header(128, 0x8664, 1, 2);
    probe(1024, 0);
    probe(1024, 1);
    header(4096, 0xaa64, 1, 2);
    probe(sizeof image, 0);
    probe(sizeof image - 1, 0);
    header(128, 0x14c, 0, 2);
    probe(1024, 0);
    header(128, 0xa641, 1, 2);
    probe(1024, 0);
    header(128, 0xa64e, 1, 2);
    probe(1024, 0);
    header(128, 0xaa64, 1, 0x2002);
    probe(1024, 0);
    header(128, 0x8664, 0, 2);
    probe(1024, 0);
    U s = header(128, 0xaa64, 1, 2);
    store(s + 12, 0xfffffff0u, 4);
    probe(1024, 0);
    store(60, 0xfffffff0u, 4);
    probe(1024, 0);
    probe(63, 0);
    CHECK(GetProcessHandleCount(GetCurrentProcess(), &after), 6);
    note(before == after);
    done();
}
