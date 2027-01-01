// Distinguish changing one open from marking the name for deletion.
// Every run is confined to an empty test directory.
#include "../filehandoff/api.h"
#include "../msipkg/report.h"
typedef struct {
    D status, pad;
    Q length;
} Io;
API int DuplicateHandle(Q, Q, Q, Q *, D, int, D);
API int GetFileInformationByHandleEx(Q, D, void *, D);
API int SetFileInformationByHandle(Q, D, const void *, D);
API D NtSetInformationFile(Q, Io *, const void *, D, D);
static const W name[] = L"終了時.bin";
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static void disposition(Q f, int nt, D flags) {
    Io io;
    if (nt)
        field(NtSetInformationFile(f, &io, &flags, sizeof flags, 64));
    else
        field(SetFileInformationByHandle(f, 21, &flags, sizeof flags) ? 0 : GetLastError());
}
static void pending(Q f) {
    unsigned char info[24];
    CHECK(GetFileInformationByHandleEx(f, 1, info, sizeof info), 1);
    field(info[20]);
}
static void lookup(void) {
    Q f = CreateFileW(name, 0x80000000, 7, 0, 3, 128, 0);
    field(f == BAD ? GetLastError() : 0);
    CHECK(f == BAD || CloseHandle(f), 2);
}
static void trial(int nt, int armed, D first, D second) {
    Q writer = CreateFileW(name, 0xc0010000, 7, 0, 1, armed ? 0x04000080 : 128, 0);
    D bytes, value = 0x311a, got = 0;
    CHECK(writer != BAD && WriteFile(writer, &value, 4, &bytes, 0) && bytes == 4, 3);
    Q dup = 0, other = CreateFileW(name, 0x80000000, 7, 0, 3, 128, 0);
    CHECK(other != BAD && DuplicateHandle(BAD, writer, BAD, &dup, 0, 0, 2), 4);
    disposition(writer, nt, first);
    pending(other);
    CHECK(CloseHandle(writer), 5);
    lookup();
    if (second)
        disposition(dup, nt, second);
    else
        field(0);
    pending(other);
    CHECK(CloseHandle(dup), 6);
    pending(other);
    lookup();
    Q next = CreateFileW(name, 0x40000000, 7, 0, 1, 128, 0);
    field(next == BAD ? GetLastError() : 0);
    field(ReadFile(other, &got, 4, &bytes, 0) && bytes == 4 && got == value);
    CHECK(CloseHandle(other) && (next == BAD || CloseHandle(next)), 7);
    lookup();
    if (GetFileAttributesW(name) != ~0u)
        CHECK(DeleteFileW(name), 8);
}
void start(void) {
    for (int i = 0; i < 2; i++) {
        trial(i, 0, 8, 9);
        trial(i, 1, 8, 0);
        trial(i, 1, 9, 0);
        trial(i, 1, 10, 0);
        trial(i, 1, 11, 0);
        trial(i, 1, 11, 9);
        trial(i, 1, 9, 11);
        trial(i, 1, 11, 8);
    }
    finish(0);
}
