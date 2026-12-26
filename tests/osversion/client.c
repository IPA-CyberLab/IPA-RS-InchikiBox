// Observe the version reported to an EXE with and without the Windows
// 10/11 compatible application marker. No inspection of host internals.
#include "../editor/windows.h"
typedef unsigned char B;
typedef struct {
  U size, major, minor, build, platform;
  W description[128], sp_major, sp_minor, suites;
  B product, reserved;
} Wide;
typedef struct {
  U size, major, minor, build, platform;
  B description[128];
  W sp_major, sp_minor, suites;
  B product, reserved;
} Ansi;
_Static_assert(sizeof(Wide) == 284 && sizeof(Ansi) == 156, "version layout");
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API U GetVersion(void);
API int GetVersionExW(Wide *);
API int GetVersionExA(Ansi *);
API U RtlGetVersion(Wide *);
API Word VerSetConditionMask(Word, U, B);
API int VerifyVersionInfoW(Wide *, U, Word);
API int VerifyVersionInfoA(Ansi *, U, Word);
API U RtlVerifyVersionInfo(Wide *, U, Word);
static U output[96], used;
static Wide native, compat, target;
static Ansi ansi;
static void note(U value) {
  if (used >= 95)
    ExitProcess(99);
  output[used++] = value;
}
static void compare(U major, U minor, U sp, B condition) {
  target.size = sizeof(Wide);
  target.major = major;
  target.minor = minor;
  target.sp_major = (W)sp;
  Word mask = 0;
  mask = VerSetConditionMask(mask, 2, condition);
  mask = VerSetConditionMask(mask, 1, condition);
  mask = VerSetConditionMask(mask, 32, condition);
  note((U)mask);
  note(RtlVerifyVersionInfo(&target, 35, mask));
  SetLastError(29);
  note(!!VerifyVersionInfoW(&target, 35, mask));
  note(GetLastError());
}
void start(void) {
  native.size = sizeof(Wide);
  note(RtlGetVersion(&native));
  note(native.major);
  note(native.minor);
  note(native.build);
  note(native.platform);
  note(native.suites);
  note(native.product);
  note(native.description[0]);
  note(native.sp_major);
  note(native.sp_minor);
  note(native.reserved);
  native.size = 276;
  note(RtlGetVersion(&native));
  native.size = 283;
  note(RtlGetVersion(&native));
  compat.size = sizeof(Wide);
  SetLastError(29);
  note(!!GetVersionExW(&compat));
  note(GetLastError());
  note(compat.major);
  note(compat.minor);
  note(compat.build);
  note(compat.platform);
  note(compat.suites == native.suites);
  note(compat.product == native.product);
  note(compat.sp_major);
  note(compat.sp_minor);
  note(compat.description[0]);
  note(GetVersion() ==
       (compat.major | (compat.minor << 8) | (compat.build << 16)));
  ansi.size = sizeof(Ansi);
  note(!!GetVersionExA(&ansi));
  note(compat.major == ansi.major && compat.minor == ansi.minor &&
       compat.build == ansi.build);
  note(compat.suites == ansi.suites && compat.product == ansi.product &&
       !ansi.sp_major);
  ansi.size = 148;
  note(!!GetVersionExA(&ansi));
  compat.size = 276;
  note(!!GetVersionExW(&compat));
  compat.size = 283;
  SetLastError(29);
  note(!!GetVersionExW(&compat));
  note(GetLastError());
  for (U flag = 1; flag <= 128; flag <<= 1)
    note((U)VerSetConditionMask(0, flag, 1));
  note((U)VerSetConditionMask(0, 3, 3));
  note((U)VerSetConditionMask(1, 1, 4));
  compare(6, 1, 0, 3);
  compare(6, 2, 0, 1);
  compare(6, 3, 0, 3);
  compare(10, 0, 0, 3);
  compare(10, 0, 1, 3);
  compare(10, 0, 0, 1);
  compare(10, 0, 0, 2);
  compare(11, 0, 0, 4);
  compare(6, 2, 0, 5);
  compare(5, 3, 2, 2);
  target.build = native.build;
  Word mask = VerSetConditionMask(0, 4, 1);
  note(RtlVerifyVersionInfo(&target, 4, mask));
  note(!!VerifyVersionInfoW(&target, 4, mask));
  target.build++;
  note(RtlVerifyVersionInfo(&target, 4, mask));
  target.product = native.product;
  mask = VerSetConditionMask(0, 128, 1);
  note(RtlVerifyVersionInfo(&target, 128, mask));
  note(!!VerifyVersionInfoW(&target, 128, mask));
  ansi.size = sizeof(Ansi);
  note(!!VerifyVersionInfoA(&ansi, 128, mask));
  target.product = 0;
  note(RtlVerifyVersionInfo(&target, 128, mask));
  target.suites = native.suites;
  note(RtlVerifyVersionInfo(&target, 64, VerSetConditionMask(0, 64, 6)));
  note(RtlVerifyVersionInfo(&target, 64, VerSetConditionMask(0, 64, 7)));
  note(RtlVerifyVersionInfo(&target, 0, 0));
  output[95] = used;
  U n;
  ExitProcess(WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) &&
                      n == sizeof output
                  ? 0
                  : 2);
}
