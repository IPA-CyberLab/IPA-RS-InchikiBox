#include "../shellpath/api.h"
void start(void) {
    H ole = GetModuleHandleW(L"OLE32.dll");
    CHECK(ole && GetProcAddress(ole, "CoTaskMemRealloc"), 1);
    CoTaskMemFree(0);
    H empty = CoTaskMemAlloc(0);
    note(empty != 0);
    B *p = CoTaskMemAlloc(47);
    B *guard = CoTaskMemRealloc(0, 47);
    CHECK(p && guard && p != guard, 2);
    note(!((Word)p & 15));
    note(!((Word)guard & 15));
    for (U i = 0; i < 47; ++i) {
        p[i] = 3 * i;
        guard[i] = i + 17;
    }
    p = CoTaskMemRealloc(p, 4097);
    CHECK(p, 3);
    p[4096] = 0x6c;
    U ok = 1;
    for (U i = 0; i < 47; ++i)
        ok &= p[i] == 3 * i && guard[i] == i + 17;
    note(ok);
    p = CoTaskMemRealloc(p, 19);
    CHECK(p, 4);
    ok = 1;
    for (U i = 0; i < 19; ++i)
        ok &= p[i] == 3 * i;
    note(ok);
    note(CoTaskMemRealloc(p, 0) == 0);
    CoTaskMemFree(guard);
    CoTaskMemFree(empty);
    p = CoTaskMemRealloc(0, 0);
    note(p != 0);
    CoTaskMemFree(p);
    for (U i = 0; i < 520; ++i) {
        H q = CoTaskMemAlloc(23);
        CHECK(q, 5);
        CoTaskMemFree(q);
    }
    note(1);
    done();
}
