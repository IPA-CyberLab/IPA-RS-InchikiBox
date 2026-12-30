// Test signed char vs byte ordering, surrogate pairs, overlap of search
// prefixes and bounded access at the last readable page of our own range.
#include "../ucrtdll/api.h"
API H VirtualAlloc(H, Q, D, D);
API int VirtualProtect(H, Q, D, D *);
API int VirtualFree(H, Q, D);
API H memchr(const void *, int, Q);
API int memcmp(const void *, const void *, Q);
#define STRINGS(P, T, U)                                                                           \
    API Q P##len(const T *);                                                                       \
    API Q P##nlen(const T *, Q);                                                                   \
    API int P##cmp(const T *, const T *);                                                          \
    API int P##ncmp(const T *, const T *, Q);                                                      \
    API T *P##chr(const T *, U);                                                                   \
    API T *P##rchr(const T *, U);                                                                  \
    API T *P##str(const T *, const T *);                                                           \
    API T *P##pbrk(const T *, const T *);                                                          \
    API Q P##spn(const T *, const T *);                                                            \
    API Q P##cspn(const T *, const T *);                                                           \
    API T *P##cpy(T *, const T *);                                                                 \
    API T *P##ncpy(T *, const T *, Q);                                                             \
    API T *P##cat(T *, const T *);                                                                 \
    API T *P##ncat(T *, const T *, Q)
STRINGS(str, char, int);
STRINGS(wcs, W, W);
static void narrow(void) {
    const char s[] = "aaaaaab\xff"
                     "ba";
    const char data[] = "a\0zZ";
    char buf[32];
    note(strlen(s));
    note(strnlen(s, 3));
    note(strnlen(s, ~0ull));
    note(strcmp("\xff", "\x01") > 0);
    note(strcmp(s, "aaa") > 0);
    note(strncmp(s, "aaa", 3));
    note(strncmp(s, "aaa", 4) > 0);
    note(strchr(s, 0) == s + 10);
    note(strchr(s, 255) == s + 7);
    note(strrchr(s, 'b') == s + 8);
    note(strchr(s, 'X') == 0);
    note(strstr(s, "aaab") == s + 3);
    note(strstr(s, "") == s);
    note(strstr(s, "baa") == 0);
    note(strpbrk(s, "bx") == s + 6);
    note(strpbrk(s, "") == 0);
    note(strspn(s, "ab"));
    note(strcspn(s, "b"));
    note(strspn(s, ""));
    note(strcspn(s, ""));
    note(strcpy(buf, "AB") == buf);
    note(strcat(buf, "Ca") == buf);
    note(strncat(buf, "xyz", 2) == buf);
    note(strcmp(buf, "ABCaxy") == 0);
    note(strncpy(buf, "h", 5) == buf);
    note(buf[0] + buf[1] + buf[2] + buf[3] + buf[4] + buf[5]);
    note(strncpy(buf, "abcde", 3) == buf && buf[2] == 'c' && !buf[3]);
    note(memchr(data, 'z', 4) == data + 2);
    note(memchr(data, 0, 1) == 0);
    note(memcmp(data, "a\0zA", 3) == 0);
    note(memcmp(data, "a\0zA", 4) > 0);
}
static void wide(void) {
    const W s[] = L"あいあいうえお";
    const W pair[] = {0xd835, 0xdd40, 0};
    W buf[32];
    note(wcslen(s));
    note(wcslen(pair));
    note(wcsnlen(s, 3));
    note(wcsnlen(pair, 1));
    note(wcscmp(L"\xffff", L"\x7fff") > 0);
    note(wcsncmp(s, L"あい", 2));
    note(wcsncmp(s, L"あい", 4) > 0);
    note(wcschr(s, L'い') == s + 1);
    note(wcsrchr(s, L'い') == s + 3);
    note(wcsrchr(s, 0) == s + 7);
    note(wcsstr(s, L"あいう") == s + 2);
    note(wcsstr(s, L"いえ") == 0);
    note(wcspbrk(s, L"えう") == s + 4);
    note(wcsspn(s, L"いあ"));
    note(wcscspn(s, L"お"));
    note(wcscpy(buf, L"窓") == buf);
    note(wcscat(buf, L"の") == buf);
    note(wcsncat(buf, L"外は晴れ", 2) == buf);
    note(wcscmp(buf, L"窓の外は") == 0);
    note(wcsncpy(buf, L"空", 3) == buf);
    note(buf[0] + buf[1] + buf[2] + buf[3]);
    note(wcsncpy(buf, L"晴れ", 1) == buf && buf[0] == L'晴' && !buf[1]);
}
static void boundary(void) {
    Byte *base = VirtualAlloc(0, 8192, 0x3000, 4);
    D before;
    CHECK(base && VirtualProtect(base + 4096, 4096, 1, &before), 3);
    char *p = (char *)base + 4093;
    p[0] = 'a';
    p[1] = 'b';
    p[2] = 'c';
    note(strnlen(p, 3));
    note(strncmp(p, "abc", 3));
    note(memchr(p, 'x', 3) == 0);
    note(memcmp(p, "abc", 3));
    char b[4] = {0, 0, 0, 'z'};
    note(strncpy(b, p, 3) == b && b[2] == 'c' && b[3] == 'z');
    p[2] = 0;
    note(strlen(p));
    note(strrchr(p, 0) == p + 2);
    W *w = (W *)(base + 4092);
    w[0] = L'窓';
    w[1] = L'辺';
    note(wcsnlen(w, 2));
    note(wcsncmp(w, L"窓辺", 2));
    w[1] = 0;
    note(wcslen(w));
    note(wcschr(w, 0) == w + 1);
    CHECK(VirtualFree(base, 0, 0x8000), 4);
}
void start(void) {
    narrow();
    wide();
    boundary();
    finish();
}
