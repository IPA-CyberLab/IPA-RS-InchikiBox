// Does a successful lookup's last error depend on the encoding, the
// first use of shell32, or the particular comparison environment?
// Only query this process's exact executable on a local test drive.
#include "../assocwide/api.h"
API int MultiByteToWideChar(U, U, const char *, int, W *, int);
static W file[512], result[260], decoded[512];
static char name[1024], bytes[260];
// The class-name comparator stops at 64 units. A staged Windows image
// path can be longer. The caller has checked n against both buffers.
static int exact_path(const W *candidate, U n) {
    for (U i = 0; i <= n; i++)
        if (candidate[i] != file[i])
            return 0;
    return 1;
}
void start(void) {
    U n = GetModuleFileNameW(0, file, COUNT(file));
    CHECK(n && n < COUNT(result), 1);
    U count = GetModuleFileNameA(0, name, COUNT(name));
    CHECK(count && count < COUNT(bytes), 2);
    CHECK(MultiByteToWideChar(0, 0, name, -1, decoded, COUNT(decoded)) == (int)n + 1, 3);
    CHECK(exact_path(decoded, n), 4);
    for (U i = 0; i < 6; ++i) {
        int ansi = ANSI_FIRST ^ ((0x26 >> i) & 1); // W,A,A,W,W,A or its inverse
        for (U j = 0; j <= n; ++j)
            result[j] = 81;
        for (U j = 0; j <= count; ++j)
            bytes[j] = 81;
        SetLastError(MARK + i);
        Word h =
            ansi ? (Word)FindExecutableA(name, 0, bytes) : (Word)FindExecutableW(file, 0, result);
        U error = GetLastError();
        int terminated = ansi ? !bytes[count] : !result[n];
        note(h > 32 ? 1 : (U)h);
        note(error);
        note(terminated && (ansi ? equal_a(name, bytes) : exact_path(result, n)));
        note(terminated);
    }
    done();
}
