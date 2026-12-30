#include "api.h"
static const W original[] = L"Long File 113.txt", other[] = L"試験用の長い名前.txt";
static W text[260] = L"Long File 113.txt";
static char narrow[260] = "Long File 113.txt";
void start(void) {
    create(original);
    create(other);
    note(GetLongPathNameW(original, 0, 0));
    note(GetLongPathNameW(original, text, sizeof original / 2 - 1));
    note(GetLongPathNameW(original, text, sizeof original / 2));
    note(equal(text, original));
    note(GetLongPathNameW(text, text, 260));
    note(equal(text, original));
    note(GetLongPathNameA(narrow, 0, 0));
    note(GetLongPathNameA(narrow, narrow, 260));
    note(equal_a(narrow, "Long File 113.txt"));
    note(GetLongPathNameW(other, text, 260));
    note(equal(text, other));
    CHECK(DeleteFileW(other), 21);
    SetLastError(1234);
    U n = GetLongPathNameW(other, text, 260);
    note(n);
    note(GetLastError());
    CHECK(DeleteFileW(original), 22);
    finish();
}
