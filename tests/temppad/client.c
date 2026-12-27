#include "../tempdir/api.h"
static W wide[525];
static char narrow[525];
static void inspect(U n) {
    for (U i = 0; i < COUNT(wide); ++i)
        wide[i] = narrow[i] = 81;
    OBS(GetTempPathW(n, wide));
    note(wide[0] == 81);
    note(wide[0] == 0);
    note(wide[1] == 81);
    note(wide[1] == 0);
    note(wide[16] == 0);
    note(wide[n - 1] == 0);
    note(wide[n] == 81);
    note(wide[259] == 0);
    note(wide[260] == 0);
    note(wide[261] == 0);
    OBS(GetTempPathA(n, narrow));
    note(narrow[0] == 81);
    note(narrow[0] == 0);
    note(narrow[n - 1] == 0);
    note(narrow[n] == 81);
}
void start(void) {
    CHECK(SetEnvironmentVariableW(L"TMP", L"C:\\Inchiki\\Top"), 1);
    inspect(24);
    inspect(524);
    CHECK(SetEnvironmentVariableW(L"TMP", L""), 2);
    inspect(1);
    inspect(3);
    inspect(524);
    done();
}
