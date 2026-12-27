// Empty environment value. Inspect sentinels in a larger private array,
// without ever recording unrelated bytes or the runner's own directory.
#include "../tempdir/api.h"
typedef U (*Query)(U, char *);
static char text[32];
static void inspect(Query fn, U n) {
    for (U i = 0; i < COUNT(text); ++i)
        text[i] = 'Q';
    OBS(fn(n, text));
    note(text[0] == '\\');
    note(!text[0]);
    note(text[0] == 'Q');
    note(!text[1]);
    note(text[1] == 'Q');
    note(text[2] == 'Q');
    note(text[n] == 'Q');
    note(text[n + 1] == 'Q');
}
void start(void) {
    CHECK(SetEnvironmentVariableW(L"TMP", L""), 1);
    for (U i = 0; i < 2; i++) {
        Query fn = i ? GetTempPath2A : GetTempPathA;
        inspect(fn, 1);
        inspect(fn, 2);
        inspect(fn, 8);
    }
    done();
}
