// Probe which condition positions affect individual fields when a caller supplies a raw mask.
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
static void scan(U flag, Word bits) {
    for (unsigned k = 0; k < 2; k++) {
        U success = 0;
        for (unsigned i = 0; i < 32; i++) {
            Word mask = (bits << (32 * k + i)) & ~((Word)1 << 63);
            if (!RtlVerifyVersionInfo(&target, flag, mask))
                success |= 1u << i;
        }
        note(success);
    }
}
static void fields(void) {
    scan(1, 1);
    scan(2, 1);
    scan(4, 1);
    scan(8, 1);
    scan(16, 1);
    scan(32, 1);
    scan(128, 1);
    scan(3, 1);
}
void start(void) {
    target.size = sizeof target;
    if (RtlGetVersion(&target))
        ExitProcess(1);
    fields();
    target.major++;
    target.minor++;
    target.build++;
    target.platform++;
    target.sp_major++;
    target.sp_minor++;
    target.product++;
    fields();
    target.major -= 2;
    target.minor = 0;
    target.build -= 2;
    target.platform -= 2;
    target.sp_major = 0;
    target.sp_minor = 0;
    target.product -= 2;
    fields();
    scan(64, 6);
    scan(64, 7);
    if (RtlGetVersion(&target))
        ExitProcess(2);
    for (unsigned i = 0; i < 8; i++) {
        scan(1u << i, 3);
        scan(1u << i, 5);
    }
    for (unsigned i = 0; i < 8; i++)
        note((U)(VerSetConditionMask(0, 1u << i, 3) >> 32));
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 2);
}
