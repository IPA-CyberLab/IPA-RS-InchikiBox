// No CRT, no file or network access. Keep the load-time pages read-only
// when the library is released to test that reload starts from scratch.
typedef unsigned long D;
typedef unsigned long long Q;
typedef unsigned char B;
typedef void *H;
#define API __declspec(dllimport)
API int VirtualProtect(void *, Q, D, D *);
API int VirtualProtectEx(H, void *, Q, D, D *);
API Q VirtualQuery(void *, void *, Q);
API H GetCurrentProcess(void);
API D GetLastError(void);
typedef struct {
    H base, allocation;
    D initial, pad;
    Q length;
    D state, protect, type, end;
} Region;
_Static_assert(sizeof(Region) == 48, "Win64 MEMORY_BASIC_INFORMATION");
__declspec(align(4096)) static volatile B area[3 * 4096] = {0x73};
static H owner;
static D step;
static int matches(B *p, D protect, Q length) {
    Region info;
    return VirtualQuery(p, &info, sizeof(info)) == sizeof(info) && info.base == p &&
           info.allocation == owner && info.state == 0x1000 && info.type == 0x1000000 &&
           info.protect == protect && info.length >= length;
}
int __stdcall DllMain(H base, D reason, H reserved) {
    (void)reserved;
    if (reason != 1)
        return 1;
    owner = base;
    B *p = (B *)area;
    if (area[0] != 0x73 || area[4096] || area[8192] || ((Q)p & 4095))
        return 0;
    area[0] = 0x14;
    area[4096] = 0x25;
    area[8192] = 0x36;
    D old = 0;
    if (!VirtualProtect(p + 4095, 2, 2, &old) || old != 4)
        return 0;
    step = 1;
    return 1;
}
__declspec(dllexport) D Verify(D local) {
    B *p = (B *)area;
    if (step != 1 || !matches(p, 2, 8192) || !matches(p + 8192, 4, 4096))
        return 4;
    D old = 0;
    if (!VirtualProtectEx(GetCurrentProcess(), p + 1, 1, 4, &old) || old != 2 ||
        !matches(p, 4, 4096) || !matches(p + 4096, 2, 4096))
        return 5;
    area[0] = 81;
    if (local == 2) {
        area[4096] = 1; // private negative test, never requested in Windows
        return 6;
    }
    if (local) {
        old = 73;
        if (VirtualProtect((void *)&Verify, 1, 4, &old) || GetLastError() != 5 || old != 73)
            return 7;
        if (VirtualProtect(owner, 4, 4, &old) || GetLastError() != 5 || old != 73)
            return 8;
        if (VirtualProtect(p, 1, 32, &old) || GetLastError() != 50 || old != 73)
            return 9;
        if (VirtualProtect(p, ~(Q)0, 2, &old) || GetLastError() != 487 || old != 73)
            return 10;
    }
    if (!VirtualProtect(p + 4095, 2, 4, &old) || old != 4 || !matches(p, 4, 12288))
        return 11;
    if (area[0] != 81 || area[4096] != 0x25 || area[8192] != 0x36)
        return 12;
    area[4096] = 0x18;
    if (!VirtualProtect(p + 4096, 1, 2, &old) || old != 4)
        return 13;
    return 0;
}
