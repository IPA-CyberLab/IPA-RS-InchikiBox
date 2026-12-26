// Compare the pairs using the actual 64-bit output of VerSetConditionMask.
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
// One bit for each major/minor condition pair. The target varies on
// either side of the native version, including across a major boundary.
static void matrix(unsigned major, unsigned minor) {
    target.major = major;
    target.minor = minor;
    for (unsigned i = 0; i < 8; i++) {
        U outcomes = 0;
        for (unsigned j = 0; j < 8; j++) {
            U status = RtlVerifyVersionInfo(
                &target, 3, VerSetConditionMask(VerSetConditionMask(0, 2, i), 1, j));
            if (!status)
                outcomes |= 1u << j;
            else if (status != 0xc0000059u)
                outcomes |= 1u << (j + 8);
        }
        note(outcomes);
    }
}
void start(void) {
    target.size = sizeof target;
    if (RtlGetVersion(&target))
        ExitProcess(1);
    matrix(10, 0);
    matrix(10, 1);
    matrix(9, 0);
    matrix(9, 99);
    matrix(11, 0);
    matrix(11, 1);
    for (unsigned sample = 0; sample < 5; sample++) {
        if (RtlGetVersion(&target))
            ExitProcess(2);
        if (sample == 0)
            target.suites = 0;
        if (sample == 1)
            target.suites = 0x100;
        if (sample == 2)
            target.suites = 1;
        if (sample == 3)
            target.suites = 0x101;
        if (sample == 4)
            target.suites = 0xffff;
        for (unsigned i = 0; i < 8; i++)
            note(RtlVerifyVersionInfo(&target, 64, VerSetConditionMask(0, 64, i)));
    }
    note((U)(VerSetConditionMask(0, 0, 0) >> 32));
    note((U)(VerSetConditionMask(0, 0, 1) >> 32));
    note((U)(VerSetConditionMask(0, 2, 0) >> 32));
    note((U)(VerSetConditionMask(0, 2, 8) >> 32));
    note((U)(VerSetConditionMask(0, 1, 1) >> 32));
    note((U)(VerSetConditionMask(0, 128, 1) >> 32));
    note((U)(VerSetConditionMask(0, 1u << 31, 1) >> 32));
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 2);
}
