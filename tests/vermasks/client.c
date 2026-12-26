// Vary the required fields without changing the application manifest.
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
static void verify(unsigned flags, Word mask) {
    note(RtlVerifyVersionInfo(&target, flags, mask));
    SetLastError(29);
    note(!!VerifyVersionInfoW(&target, flags, mask));
    note(GetLastError());
}
void start(void) {
    target.size = sizeof target;
    if (RtlGetVersion(&target))
        ExitProcess(1);
    Word gt = 0, lt = 0;
    for (unsigned field = 1; field <= 128; field *= 2) {
        gt = VerSetConditionMask(gt, field, 2);
        lt = VerSetConditionMask(lt, field, 4);
        verify(field, gt);
    }
    verify(3, gt);
    verify(35, gt);
    verify(51, gt);
    verify(51, lt);
    verify(0, 0);
    verify(3, 0);
    verify(3, 24);
    verify(3, 3);
    target.major--;
    verify(3, 0);
    verify(3, 3);
    verify(3, 24);
    verify(3, 9);
    target.major++;
    target.minor++;
    verify(3, gt);
    verify(3, lt);
    verify(3, VerSetConditionMask(1, 2, 3));
    verify(3, VerSetConditionMask(5, 2, 1));
    verify(3, VerSetConditionMask(5, 2, 3));
    target.suites = 0;
    verify(64, VerSetConditionMask(0, 64, 6));
    verify(64, VerSetConditionMask(0, 64, 7));
    verify(64, VerSetConditionMask(0, 64, 1));
    verify(256, VerSetConditionMask(0, 256, 3));
    verify(4, 0);
    verify(4, VerSetConditionMask(0, 4, 6));
    note((U)VerSetConditionMask(0, 1024, 1));
    note((U)VerSetConditionMask(0, 2048, 1));
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 2);
}
