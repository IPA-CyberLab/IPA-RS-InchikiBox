// Compare signs, pointer positions, writes and independent continuation
// cursors. Each thread tokenizes its own writable buffers.
#include "../ucrtdll/api.h"
API int _stricmp(const char *, const char *);
API int _wcsicmp(const W *, const W *);
API int _strnicmp(const char *, const char *, Q);
API int _wcsnicmp(const W *, const W *, Q);
API int _memicmp(const void *, const void *, Q);
API H _memccpy(H, const void *, int, Q);
API char *strtok(char *, const char *);
// Supply a valid third argument on Win64 and observe whether the
// exported wcstok uses it. wcstok_s has an explicit context slot.
API W *wcstok(W *, const W *, W **);
API char *strtok_s(char *, const char *, char **);
API W *wcstok_s(W *, const W *, W **);
API H CreateThread(H, Q, D (*)(H), H, D, D *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
static void cmp(int n) {
    note(n > 0 ? 1 : n < 0 ? 2 : 0);
}
static void part(const void *base, const void *p, unsigned width) {
    note(!p ? 0 : 1 + ((Q)p - (Q)base) / width);
}
static D child(H arg) {
    (void)arg;
    char s[] = "a,b,c";
    part(s, strtok(s, ","), 1);
    part(s, strtok(0, ","), 1);
    note(s[1]);
    note(s[3]);
    W w[] = L"水火月";
    W *next = 0;
    part(w, wcstok(w, L"火", &next), 2);
    part(w, next, 2);
    note(w[1]);
    return 0;
}
void start(void) {
    cmp(_stricmp("NewFile", "NEWfILE"));
    cmp(_stricmp("A", "b"));
    cmp(_stricmp("Hello", "HELL"));
    cmp(_stricmp("Z", "["));
    cmp(_stricmp("\xfe", "\x7f"));
    cmp(_wcsicmp(L"日本A語", L"日本a語"));
    cmp(_wcsicmp(L"東", L"京"));
    cmp(_wcsicmp(L"Ａ", L"ａ"));
    cmp(_strnicmp("aX", "AY", 1));
    cmp(_strnicmp("aX", "AY", 2));
    cmp(_wcsnicmp(L"AB\0x", L"ab\0y", 4));
    cmp(_wcsnicmp(L"ABC", L"ABD", 0));
    cmp(_memicmp("Ab\0c", "aB\0d", 4));
    cmp(_memicmp("\377QQ", "\376qq", 3));
    cmp(_memicmp("Ab\0c", "aB\0d", 3));
    char dest[8] = "1234567";
    part(dest, _memccpy(dest, "AX\0Y", 256, 4), 1);
    note(dest[0]);
    note(dest[1]);
    note(dest[2]);
    note(dest[3]);
    part(dest, _memccpy(dest, "Z123", '3', 3), 1);
    note(dest[2]);
    note(dest[3]);
    part(dest, _memccpy(dest, "X", 'X', 0), 1);
    note(dest[0]);
    char text[] = " ,a,,bc:X";
    W words[] = L"、、一、二月、";
    W *p = 0;
    part(text, strtok(text, ", "), 1);
    note(text[3]);
    part(words, wcstok(words, L"、", &p), 2);
    part(words, p, 2);
    note(words[3]);
    H t = CreateThread(0, 0, child, 0, 0, 0);
    CHECK(t && WaitForSingleObject(t, 0xffffffff) == 0 && CloseHandle(t), 4);
    part(text, strtok(0, ",:"), 1);
    note(text[7]);
    part(words, wcstok(0, L"、", &p), 2);
    part(words, p, 2);
    note(words[6]);
    part(text, strtok(0, ""), 1);
    part(text, strtok(0, ""), 1);
    part(words, wcstok(0, L"、", &p), 2);
    part(words, p, 2);
#ifndef LEGACY
    char a[] = "x:yz,,w", b[] = ";a;b";
    char *i = 0, *j = 0;
    part(a, strtok_s(a, ":", &i), 1);
    part(a, i, 1);
    part(b, strtok_s(b, ";", &j), 1);
    part(b, j, 1);
    part(a, strtok_s(0, ",", &i), 1);
    part(a, i, 1);
    part(a, strtok_s(0, ",", &i), 1);
    part(a, i, 1);
    part(a, strtok_s(0, ",", &i), 1);
    part(a, i, 1);
    part(b, strtok_s(0, ";", &j), 1);
    part(b, j, 1);
    W w[] = L"一日、二日、三日";
    W *k = 0;
    part(w, wcstok_s(w, L"、", &k), 2);
    part(w, k, 2);
    note(w[2]);
    part(w, wcstok_s(0, L"日", &k), 2);
    part(w, k, 2);
    note(w[4]);
    part(w, wcstok_s(0, L"、", &k), 2);
    part(w, k, 2);
    part(w, wcstok_s(0, L"、", &k), 2);
    part(w, k, 2);
#endif
    finish();
}
