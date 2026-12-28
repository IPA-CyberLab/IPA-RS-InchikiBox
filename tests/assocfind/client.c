// Comparison host: look up only the absolute path of our own staged EXE.
// No execution, DDE client or registry write is requested by the fixture.
#include "../assocwide/api.h"
API int MultiByteToWideChar(U, U, const char *, int, W *, int);
static W file[512], result[260], decoded[512];
static char name[1024], bytes[260];
void start(void) {
    U n = GetModuleFileNameW(0, file, COUNT(file));
    CHECK(n && n < COUNT(result), 1);
    U count = GetModuleFileNameA(0, name, COUNT(name));
    CHECK(count && count < COUNT(bytes), 2);
    CHECK(MultiByteToWideChar(0, 0, name, -1, decoded, COUNT(decoded)) == (int)n + 1, 3);
    for (U i = 0; i <= n; i++) {
        CHECK(decoded[i] == file[i], 4);
        result[i] = 81;
    }
    for (U i = 0; i <= count; ++i)
        bytes[i] = 81;
    SetLastError(MARK);
    Word h = (Word)FindExecutableW(file, 0, result);
    note(h > 32 ? 1 : (U)h);
    note(GetLastError());
    int exact = 1;
    for (U i = 0; i <= n; i++)
        exact &= file[i] == result[i];
    note(exact);
    note(!result[n]);
    SetLastError(MARK);
    h = (Word)FindExecutableA(name, 0, bytes);
    note(h > 32 ? 1 : (U)h);
    note(GetLastError());
    note(equal_a(name, bytes));
    note(!bytes[count]);
    done();
}
