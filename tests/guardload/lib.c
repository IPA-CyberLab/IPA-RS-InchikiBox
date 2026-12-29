typedef unsigned long long Q;
typedef unsigned long D;
typedef unsigned short W;
typedef unsigned char B;
#define API __declspec(dllimport)
API int VirtualProtect(void *, Q, D, D *);
API int GetStringTypeW(D, const W *, int, W *);
extern volatile Q __security_cookie;
extern volatile D checked;
__declspec(align(4096)) static volatile B area[4096] = {23};
static Q initial;
static D at_attach;
__declspec(noinline) static int guarded(D depth) {
    volatile B nested[64];
    nested[depth] = (B)(depth + area[0]);
    if (depth && !guarded(depth - 1))
        return 0;
    return nested[depth] == (B)(depth + 35);
}
int __stdcall DllMain(void *base, D reason, void *reserved) {
    (void)base;
    (void)reserved;
    if (reason != 1)
        return 1;
    if (initial || checked || area[0] != 23)
        return 0;
    initial = __security_cookie;
    D previous = 0;
    area[0] = 35;
    if (!VirtualProtect((void *)area, 4096, 2, &previous) || previous != 4)
        return 0;
    if (!guarded(7) || checked != 8)
        return 0;
    at_attach = checked;
    return 1;
}
// Compare only inside the test process. Never print cookies or addresses.
__declspec(dllexport) D Verify(Q *last, Q program) {
    if (initial != __security_cookie || initial == program || at_attach != 8)
        return 1;
    W type[3] = {0};
    if (!GetStringTypeW(1, L"Aa0", 3, type) ||
        type[0] != 897 || type[1] != 898 || type[2] != 644)
        return 2;
    D before = checked;
    if (!guarded(5) || checked - before != 6)
        return 3;
    D flags = 4 + (initial >> 48 == 0 ? 2 : 0) + (initial != *last);
    *last = initial;
    return flags;
}
