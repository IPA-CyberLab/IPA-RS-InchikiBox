// Exercise the private icon table with a valid data-only PE. A failed
// two-handle request must leave both outputs unchanged and release space.
#include "../iconmono/api.h"
API U ExtractIconExW(const W *, int, H *, H *, U);
API U ExtractIconExA(const char *, int, H *, H *, U);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int CloseHandle(H);
static const W path[] = L"Installer\\Badge.exe";
void start(void) {
    H a = (H)7, b = (H)8;
    CHECK(ExtractIconExA("Installer\\absent.ico", 0, &a, 0, 1) == ~0u && GetLastError() == 2 &&
              a == (H)7,
          1);
    CHECK(ExtractIconExW(path, 0, &a, &a, 1) == ~0u && GetLastError() == 87 && a == (H)7, 2);
    CHECK(!ExtractIconExW(path, 0, &a, 0, 0) && a == (H)7, 3);
    CHECK(!ExtractIconExW(path, (int)0x80000000, &a, 0, 1) && a == (H)7, 4);
    H lock = CreateFileW(path, 0x80000000, 0, 0, 3, 0x80, 0);
    CHECK(lock != (H)-1, 5);
    CHECK(ExtractIconExW(path, 0, &a, 0, 1) == ~0u && GetLastError() == 32 && a == (H)7, 6);
    CHECK(CloseHandle(lock), 7);
    CHECK(ExtractIconExW(L"GuestApp\\job.exe", 0, &a, 0, 1) == ~0u && GetLastError() == 50 &&
              a == (H)7,
          8);
    H slots[15];
    CHECK(ExtractIconExW(path, 0, slots, 0, 1) == 1 && slots[0], 9);
    for (U i = 1; i < 15; ++i) {
        slots[i] = CopyIcon(slots[0]);
        CHECK(slots[i], 10);
    }
    CHECK(ExtractIconExW(path, 0, &a, &b, 1) == ~0u && GetLastError() == 8, 11);
    CHECK(a == (H)7 && b == (H)8, 12);
    CHECK(ExtractIconExW(path, 0, 0, &b, 1) == 1 && b && b != (H)8, 13);
    CHECK(!CopyIcon(b) && GetLastError() == 8, 14);
    CHECK(DestroyIcon(b) && !DestroyIcon(b) && GetLastError() == 1414, 15);
    for (U i = 0; i < 15; ++i)
        CHECK(DestroyIcon(slots[i]), 16);
    CHECK(ExtractIconExA("Installer\\Badge.exe", 0, &a, 0, 1) == 1 && a != b, 17);
    CHECK(DestroyIcon(a), 18);
    ExitProcess(0);
}
