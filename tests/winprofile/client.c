// Compare contracts. No computer or account name is sent to stdout.
#include "../windirs/api.h"
static W text[520], original[520];
static char bytes[520];
typedef int (*Wide)(W *, U *);
typedef int (*Narrow)(char *, U *);
static void inspect(Wide wide, Narrow narrow, U user) {
    U n = 1, a = 1;
    text[0] = bytes[0] = 81;
    text[1] = bytes[1] = 82;
    OBS(wide(text, &n) != 0);
    note(n > 1 && n <= COUNT(text));
    note(text[0] == 81);
    note(text[1] == 82);
    OBS(narrow(bytes, &a) != 0);
    note(a > 1 && a <= COUNT(bytes));
    note(bytes[0] == 81);
    note(bytes[1] == 82);
    CHECK(n > 1 && n < 512 && a > 1 && a < 512, 1);
    U before = n;
    text[n] = bytes[a] = 83;
    OBS(wide(text, &n) != 0);
    note(n == wlen(text) + user);
    note(before == wlen(text) + 1);
    note(text[before] == 83);
    before = a;
    OBS(narrow(bytes, &a) != 0);
    note(a == alen(bytes) + user);
    note(before == alen(bytes) + 1);
    note(bytes[before] == 83);
    n = COUNT(original);
    CHECK(wide(original, &n), 2);
    CHECK(SetEnvironmentVariableW(user ? L"USERNAME" : L"COMPUTERNAME", L"ChangedForTest"), 3);
    n = COUNT(text);
    note(wide(text, &n) && same16(text, original));
}
void start(void) {
    inspect(GetComputerNameW, GetComputerNameA, 0);
    inspect(GetUserNameW, GetUserNameA, 1);
    done();
}
