// A four-handle request with only three private slots left must not
// publish a partial result or occupy a slot once it reports failure.
#include "../iconmono/api.h"
API U ExtractIconExW(const W *, int, H *, H *, U);
static const W path[] = L"Installer\\Badge.exe";
void start(void) {
    H a[4] = {(H)1, (H)2, (H)3, (H)4}, held[13];
    CHECK(ExtractIconExW(path, 0, held, 0, 1) == 1 && held[0], 1);
    for (U i = 1; i < 13; ++i) {
        held[i] = CopyIcon(held[0]);
        CHECK(held[i], 2);
    }
    CHECK(ExtractIconExW(path, 0, a, a + 1, 2) == ~0u && GetLastError() == 87, 3);
    CHECK(ExtractIconExW(path, 0, a, a + 2, 2) == ~0u && GetLastError() == 8, 4);
    for (U i = 0; i < 4; ++i)
        CHECK(a[i] == (H)(unsigned long long)(i + 1), 5);
    CHECK(ExtractIconExW(path, 0, a, 0, 2) == 2 && a[0] && a[1] && a[0] != a[1], 6);
    CHECK(ExtractIconExW(path, 0, 0, a + 2, 1) == 1 && a[2] && a[3] == (H)4, 7);
    CHECK(!CopyIcon(a[0]) && GetLastError() == 8, 8);
    for (U i = 0; i < 13; ++i)
        CHECK(DestroyIcon(held[i]), 9);
    for (U i = 0; i < 3; ++i)
        CHECK(DestroyIcon(a[i]), 10);
    CHECK(ExtractIconExW(path, 0, a, a + 2, 2) == 2, 11);
    for (U i = 0; i < 4; ++i) {
        CHECK(DestroyIcon(a[i]), 12);
        CHECK(!DestroyIcon(a[i]) && GetLastError() == 1414, 13);
    }
    ExitProcess(0);
}
