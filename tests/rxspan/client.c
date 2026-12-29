// Only the fixed DOS prefix, PE signature and section table are read.
// Report the extent of a non-writable executable section, no payload.
#include "../msipkg/output.h"
API int ReadFile(Q, void *, D, D *, void *);
API int SetFilePointerEx(Q, Q, Q *, D);
API int GetFileSizeEx(Q, Q *);
static B header[4096];
static D word(D i) { return header[i] + (D)header[i+1] * 256; }
static D dword(D i) { return word(i) + (word(i + 2) << 16); }
static void fetch(Q f, D offset, D n) {
    Q pos;
    D used;
    CHECK(SetFilePointerEx(f, offset, &pos, 0) && pos == offset, 31);
    CHECK(n <= sizeof(header) && ReadFile(f, header, n, &used, 0) && used == n, 32);
}
void start(void) {
    const W *path = GetCommandLineW();
    int quoted = 0;
    while (*path) {
        if (*path == '"') quoted = !quoted;
        if (*path == ' ' && !quoted) break;
        path++;
    }
    CHECK(*path && *++path, 10);
    Q file = CreateFileW(path, 0x80000000u, 1, 0, 3, 0x80, 0), length;
    CHECK(file != ~0ull && GetFileSizeEx(file, &length) && length <= 33554432, 11);
    fetch(file, 0, 64);
    D pos = dword(60);
    CHECK(word(0) == 0x5a4d && pos >= 64 && pos <= 8192, 12);
    fetch(file, pos, 24);
    D count = word(6);
    CHECK(dword(0) == 0x4550 && word(20) == 240 && count && count <= 96, 13);
    fetch(file, pos + 24, 240 + count * 40);
    D headers = dword(60);
    CHECK(word(0) == 523 && headers >= pos + 264 + count * 40 && headers <= 65536, 14);
    D longest = 0, first = 0, raw = 0;
    for (D i = 0; i < count; i++) {
        D s = i * 40 + 240;
        if ((dword(s + 36) & 0xe0000000u) != 0x60000000u)
            continue;
        D n = dword(s + 16), start = dword(s + 20), v = dword(s + 12);
        if (n > dword(s + 8))
            n = dword(s + 8);
        CHECK(start >= headers && start + (Q)n <= length && v >= headers, 15);
        if (n > longest) {
            longest = n;
            first = v;
            raw = start;
        }
    }
    CHECK(CloseHandle(file), 16);
    append("headers="); number(headers);
    append(" rx="); number(longest);
    append(" rva="); number(first);
    append(" raw="); number(raw);
    finish(0);
}
