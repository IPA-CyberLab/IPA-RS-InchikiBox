#include "../msipkg/output.h"
typedef void *H;
typedef D (*Verify)(Q *, Q);
API H LoadLibraryW(const W *);
API int FreeLibrary(H);
API Verify GetProcAddress(H, const char *);
extern volatile Q __security_cookie;
__declspec(noinline) static D run(Q *last) {
    H lib = LoadLibraryW(L"IBGuard.dll");
    CHECK(lib, 1);
    Verify verify = GetProcAddress(lib, "Verify");
    CHECK(verify, 2);
    D flags = verify(last, __security_cookie);
    CHECK(flags >= 4 && flags <= 7, 10 + flags);
    CHECK(FreeLibrary(lib), 3);
    return flags;
}
void start(void) {
    Q last = 0;
    D first = run(&last);
    CHECK(first & 1, 4);
    D next = run(&last);
    CHECK((first & 2) == (next & 2), 5);
    append("two=1 high-clear=");
    number((next >> 1) & 1);
    append(" new=");
    number(next & 1);
    finish(0);
}
