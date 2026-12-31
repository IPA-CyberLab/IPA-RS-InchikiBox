// All lengths count UTF-16 code units. No current locale, file or network.
#include "../winstring/api.h"
API D WindowsTrimStringStart(Q, Q, Q *);
API D WindowsTrimStringEnd(Q, Q, Q *);
API D WindowsReplaceString(Q, Q, Q, Q *);

static Q make(const W *p, D n) {
    Q h = 0;
    if (WindowsCreateString(p, n, &h))
        ExitProcess(1);
    return h;
}
#define S(literal) make(literal, sizeof(literal) / sizeof(W) - 1)
static void release(Q h) {
    if (WindowsDeleteString(h))
        ExitProcess(2);
}
static void changed(Q s, Q old, Q replacement, const W *want, D count, D code) {
    Q out = 0;
    if (WindowsReplaceString(s, old, replacement, &out) || !matches(out, want, count))
        ExitProcess(code);
    release(out);
    release(s);
    release(old);
    release(replacement);
}
static void trim(void) {
    Q s = S(L"京京東 文字 京東京"), chars = S(L"東 京東");
    Q left = 0, right = 0, both = 0;
    if (WindowsTrimStringStart(s, chars, &left) || !matches(left, L"文字 京東京", 6))
        ExitProcess(3);
    if (WindowsTrimStringEnd(s, chars, &right) || !matches(right, L"京京東 文字", 6))
        ExitProcess(4);
    if (WindowsTrimStringEnd(left, chars, &both) || !matches(both, L"文字", 2))
        ExitProcess(5);
    release(left);
    release(right);
    release(both);
    if (WindowsTrimStringEnd(chars, chars, &right) || right ||
        WindowsTrimStringStart(0, chars, &left) || left)
        ExitProcess(6);
    if (WindowsTrimStringStart(s, 0, &left) != 0x80070057 ||
        WindowsTrimStringEnd(s, 0, &right) != 0x80070057 ||
        WindowsReplaceString(s, 0, chars, &both) != 0x80070057)
        ExitProcess(7);
    release(chars);
    release(s);
}
static Q fast(void) {
    W input[] = L"日本";
    Header h;
    Q ref = 0, miss = S(L"本日"), result = 0;
    if (WindowsCreateStringReference(input, 2, &h, &ref) ||
        WindowsReplaceString(ref, miss, 0, &result))
        ExitProcess(8);
    release(ref);
    release(miss);
    input[0] = 'X';
    if (!matches(result, L"日本", 2))
        ExitProcess(9);
    return result;
}
void start(void) {
    trim();
    release(fast());
    changed(S(L"東京大阪東京"), S(L"東京"), S(L"日本語"), L"日本語大阪日本語", 8, 10);
    changed(S(L"aaaaa"), S(L"aa"), S(L"X"), L"XXa", 3, 11);
    changed(S(L"abababaca"), S(L"ababa"), S(L"_"), L"_baca", 5, 12);
    changed(S(L"aba"), S(L"a"), S(L"ba"), L"babba", 5, 13);
    changed(S(L"a\0b\0c"), S(L"\0"), S(L" "), L"a b c", 5, 14);
    changed(S(L"日本語"), S(L"日本語"), 0, L"", 0, 15);
    changed(S(L"日"), S(L"日本"), 0, L"日", 1, 16);
    changed(0, S(L"x"), 0, L"", 0, 17);
    changed(S(L"XxX"), S(L"x"), 0, L"XX", 2, 18);
    changed(S(L"\U0001f5fb\U0001f5fb"), S(L"\U0001f5fb"), S(L"山"), L"山山", 2, 19);
    ExitProcess(0);
}
