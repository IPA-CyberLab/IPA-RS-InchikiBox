// Only relay.dll is statically imported. ibhelper.dll is transitively loaded.
#define INITIAL 300
#define MARKS "hckl"
#include "../modules/common.h"
typedef unsigned long long Q;
typedef unsigned short W;
API D Advance(D);
API D OrdinalOnly(D);
API H CreateThread(H, Q, D (*)(H), H, D, D *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API H LoadLibraryW(const W *);
API H GetModuleHandleW(const W *);
API D GetModuleFileNameW(H, W *, D);
API Proc GetProcAddress(H, const char *);
API int FreeLibrary(H);
API Q VirtualQuery(Proc, Q *, Q);
static Proc forwarded, inner, outer, ordinal;
static void identity(H h, Proc fn, const W *expected, D bytes) {
    Q info[6];
    CHECK(VirtualQuery(fn, info, 48) == 48 && (H)info[1] == h, 24);
    W text[260];
    D n = GetModuleFileNameW(h, text, 260);
    CHECK(n >= bytes && n < 260 && !text[n], 25);
    for (D i = 0; i < bytes; i++)
        CHECK((text[n - bytes + i] | 32) == (expected[i] | 32), 26);
}
static D thread(H ignored) {
    (void)ignored;
    CHECK(value == 301 && ordinal(0) == 202, 31);
    CHECK(Advance(8) == 202102 && inner(0) == 110 && ordinal(0) == 210, 32);
    mark('T');
    return 0;
}
void start(void) {
    mark('M');
    H a = GetModuleHandleW(L"IbHelper"), b = GetModuleHandleW(L"RELAY.DLL");
    CHECK(a && b && a != b && value == 301, 1);
    CHECK(LoadLibraryW(L"relay") == b && LoadLibraryW(L"IBHELPER.DLL") == a, 2);
    outer = GetProcAddress(b, "Advance");
    inner = GetProcAddress(a, "Advance");
    forwarded = GetProcAddress(b, "Forwarded");
    ordinal = GetProcAddress(b, (const char *)3);
    CHECK(outer && inner && outer != inner && forwarded == inner, 3);
    CHECK(ordinal && !GetProcAddress(b, "OrdinalOnly") &&
              GetProcAddress(b, (const char *)1) == outer,
          4);
    CHECK(GetProcAddress(b, "ByOrdinal") == inner, 5);
    CHECK(!GetProcAddress(a, "Forwarded"), 6);
    identity(b, outer, L"relay.dll", 9);
    identity(a, forwarded, L"ibhelper.dll", 12);
    CHECK(Advance(3) == 202102 && forwarded(0) == 105 && ordinal(0) == 205, 7);
    CHECK(outer(7) == 205105 && inner(0) == 112 && OrdinalOnly(1) == 213, 8);
    CHECK(FreeLibrary(a) && FreeLibrary(b), 9);
    H t = CreateThread(0, 0, thread, 0, 0, 0);
    CHECK(t && !WaitForSingleObject(t, 3000) && CloseHandle(t), 10);
    CHECK(Advance(0) == 212112 && OrdinalOnly(0) == 212 && value == 301, 11);
    mark('X');
    ExitProcess(0);
}
