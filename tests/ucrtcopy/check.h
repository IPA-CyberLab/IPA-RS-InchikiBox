// Record written bytes and the untouched tail on both sides of every call.
#include "functions.h"
static char text[12];
static W wide[12];
static void reset(void) {
    for (D i = 0; i < COUNT(text); i++) {
        text[i] = (char)('a' + i);
        wide[i] = (W)(0x410 + i);
    }
    text[3] = 0;
    wide[3] = 0;
    *_errno() = 57;
}
static void inspect(int result, int w) {
    D hash = 7;
    for (D i = 0; i < COUNT(text); i++)
        hash = hash * 131 + (w ? wide[i] : (Byte)text[i]);
    note(result);
    note(*_errno());
    note(hash);
}
#define TEST(w, expr)                                                                              \
    do {                                                                                           \
        reset();                                                                                   \
        inspect((expr), w);                                                                        \
    } while (0)
void start(void) {
    TEST(0, memcpy_s(text + 1, 6, "K\0abc", 5));
    TEST(0, memmove_s(text + 2, 9, text + 1, 8));
    TEST(0, memmove_s(text, 10, text + 2, 10));
    TEST(0, memcpy_s(0, 0, 0, 0));
    TEST(0, strcpy_s(text + 1, 6, "short"));
    TEST(0, strcat_s(text, 8, "abcd"));
    TEST(0, strncpy_s(text, 3, "abcde", 2));
    TEST(0, strncpy_s(text, 9, "a", 6));
    TEST(0, strncat_s(text, 10, "12345", 3));
    TEST(0, strncpy_s(text, 4, "123456", ~0ull));
    TEST(0, strncat_s(text, 6, "12345", ~0ull));
    TEST(0, strncpy_s(text, 1, "A", ~0ull));
    TEST(0, strncat_s(text, 4, "", ~0ull));
    TEST(0, strncpy_s(text, 5, 0, 0));
    TEST(0, strncat_s(text, 8, 0, 0));
    TEST(1, wcscpy_s(wide + 1, 4, L"大阪城"));
    TEST(1, wcscat_s(wide, 6, L"電車"));
    TEST(1, wcsncpy_s(wide, 9, L"水", 7));
    TEST(1, wcsncpy_s(wide, 3, L"abcde", 2));
    TEST(1, wcsncat_s(wide, 10, L"月火水木金", 3));
    TEST(1, wcsncpy_s(wide, 3, L"一二三", ~0ull));
    TEST(1, wcsncat_s(wide, 6, L"四五六", ~0ull));
    TEST(1, wcsncpy_s(wide, 2, L"\U0001f609", ~0ull));
    TEST(1, wcsncat_s(wide, 6, L"十二", ~0ull));
#ifndef LEGACY
    TEST(1, wmemcpy_s(wide, 7, L"東京駅\0前", 5));
    TEST(1, wmemmove_s(wide + 2, 10, wide, 10));
    TEST(1, wmemmove_s(wide, 10, wide + 2, 10));
#endif
    finish();
}
