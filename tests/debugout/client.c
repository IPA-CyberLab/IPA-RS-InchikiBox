// Debug strings must never be redirected into either of the standard streams.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API int IsDebuggerPresent(void);
API void OutputDebugStringA(const char *);
API void SetLastError(D);
API D GetLastError(void);
typedef void (*OutputW)(const W *);
void start(void) {
    CHECK(!IsDebuggerPresent(), 1);
    Q k = GetModuleHandleW(L"kernel32.dll");
    OutputW debug = (OutputW)GetProcAddress(k, "OutputDebugStringW");
    CHECK(debug, 2);
    SetLastError(8123);
    debug(L"\x65e5\x672c\x8a9e\n");
    D w = GetLastError();
    SetLastError(5432);
    OutputDebugStringA("private\x1b[0m\n");
    D a = GetLastError();
    debug(L"");
    OutputDebugStringA("");
    append("debugger=0 wide=");
    number(w);
    append(" ansi=");
    number(a);
    finish(0);
}
