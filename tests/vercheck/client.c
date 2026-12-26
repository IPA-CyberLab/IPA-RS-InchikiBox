// Observe size validation and writes, SP hierarchy and the Windows 8.1 marker.
#include "../editor/windows.h"
typedef unsigned char B;
typedef struct {
    U size, major, minor, build, platform;
    W description[128], sp_major, sp_minor, suites;
    B product, reserved;
} Wide;
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API int GetVersionExW(Wide *);
API int GetVersionExA(void *);
API U RtlGetVersion(Wide *);
API Word VerSetConditionMask(Word, U, B);
API int VerifyVersionInfoW(Wide *, U, Word);
API U RtlVerifyVersionInfo(Wide *, U, Word);
static U output[96], used;
static Wide target;
static void note(U value) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = value;
}
static void inspect(U size, U method) {
    for (unsigned i = 0; i < sizeof(target); i++)
        ((volatile B *)&target)[i] = 0xcc;
    target.size = size;
    SetLastError(29);
    note(method == 0   ? RtlGetVersion(&target)
         : method == 1 ? !!GetVersionExW(&target)
                       : !!GetVersionExA(&target));
    note(GetLastError());
    note(target.major);
    note(target.minor);
    note(target.build != 0xcccccccc);
    note(target.description[0]);
    note(target.description[5]);
    note(((B *)&target)[method == 2 ? 148 : 276]);
    note(((B *)&target)[method == 2 ? 155 : 283]);
    note(target.size);
}
static void verify(unsigned flags, Word mask) {
    note(RtlVerifyVersionInfo(&target, flags, mask));
    SetLastError(29);
    note(!!VerifyVersionInfoW(&target, flags, mask));
    note(GetLastError());
}
void start(void) {
    inspect(283, 0);
    inspect(276, 0);
    inspect(284, 0);
    inspect(284, 1);
    note(target.build);
    inspect(156, 2);
    inspect(155, 2);
    inspect(283, 1);
    target.size = 284;
    target.major = 6;
    target.minor = 3;
    verify(3, 9);
    verify(3, 24);
    verify(3, 0);
    target.major = 10;
    target.minor = 0;
    verify(3, 9);
    verify(3, 18);
    verify(3, 36);
    target.size = 0;
    verify(3, 9);
    note((U)VerSetConditionMask(0, 256, 1));
    note((U)VerSetConditionMask(0, 1, 8));
    note((U)VerSetConditionMask(0, 1, 9));
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 2);
}
