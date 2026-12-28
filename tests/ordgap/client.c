#include "../msipkg/output.h"
API Q LoadLibraryA(const char *);
API D FreeLibrary(Q);
API D GetLastError(void);
API void SetLastError(D);
typedef D (*Entry)(D);
API Entry GetProcAddress(Q, const char *);
static D miss(Q dll, const char *key) {
    SetLastError(0x12345678);
    Entry result = GetProcAddress(dll, key);
    D error = GetLastError();
    CHECK(!result, 21);
    return error;
}
void start(void) {
    for (D i = 0; i < 2; i++) {
        Q dll = LoadLibraryA("IBOrdGap.dll");
        CHECK(dll, 10);
        Entry first = GetProcAddress(dll, "First");
        Entry last = GetProcAddress(dll, (const char *)9);
        CHECK(first && first == GetProcAddress(dll, (const char *)7) && first(5) == 42, 11);
        CHECK(last && last(5) == 32, 12);
        append(i ? "/" : "miss=");
        number(miss(dll, "Last"));
        append(",");
        number(miss(dll, 0));
        append(",");
        number(miss(dll, (const char *)6));
        append(",");
        number(miss(dll, (const char *)10));
        // Documented sparse export tables can give a non-null invalid
        // address for a gap. Never dereference or call the result.
        SetLastError(0x12345678);
        Entry gap = GetProcAddress(dll, (const char *)8);
        D error = GetLastError();
        append(",");
        number(!gap ? 0 : (Q)gap == dll ? 1 : 2);
        append(",");
        number(error);
        CHECK(FreeLibrary(dll), 15);
    }
    finish(0);
}
