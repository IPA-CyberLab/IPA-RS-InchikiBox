// Inspect only the path installed by this process. Never read the runner's TMP.
#include "../tempdir/api.h"
static W buf[40];
static void size(U n) {
    for (U i = 0; i < COUNT(buf); ++i)
        buf[i] = 0x5151;
    OBS(GetTempPathW(n, buf));
    note(buf[0]);
    note(buf[n ? n - 1 : 0]);
    note(buf[n]);
    note(buf[13]);
    note(buf[14]);
    note(buf[15]);
}
void start(void) {
    CHECK(SetEnvironmentVariableW(L"TMP", L"C:\\Inchiki\\Top"), 1);
    size(0);
    size(1);
    size(14);
    size(15);
    size(16);
    size(17);
    CHECK(SetEnvironmentVariableW(L"TMP", L"C:\\Inchiki\\Top\\"), 2);
    size(14);
    size(15);
    size(16);
    CHECK(SetEnvironmentVariableW(L"TMP", L""), 3);
    size(2);
    size(3);
    done();
}
