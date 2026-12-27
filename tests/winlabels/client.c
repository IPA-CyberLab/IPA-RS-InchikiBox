// Linux runtime only. A synthetic name is checked for the exact guest
// format before output. This test is never run on the Windows reference.
#include "../windirs/api.h"
static W name[64], env[64];
static char ascii[16];
void start(void) {
    U n = COUNT(name);
    CHECK(GetComputerNameW(name, &n) && n == 15, 1);
    CHECK(name[0] == 'I' && name[1] == 'B' && name[2] == '-', 2);
    for (U i = 3; i < n; ++i)
        CHECK((name[i] >= 'A' && name[i] <= 'F') || (name[i] >= '0' && name[i] <= '9'), 3);
    CHECK(GetEnvironmentVariableW(L"COMPUTERNAME", env, COUNT(env)) == n && same16(env, name), 4);
    CHECK(GetEnvironmentVariableW(L"USERDOMAIN", env, COUNT(env)) == n && same16(env, name), 5);
    U count = COUNT(ascii);
    CHECK(GetComputerNameExA(5, ascii, &count) && count == n, 6);
    for (U i = 0; i < n; ++i)
        CHECK((U)ascii[i] == name[i], 7);
    n = COUNT(name);
    CHECK(GetUserNameW(name, &n) && n == 6 && same16(name, L"Guest"), 8);
    CHECK(GetEnvironmentVariableW(L"USERNAME", env, COUNT(env)) == 5 && same16(name, env), 9);
    n = COUNT(env);
    CHECK(GetComputerNameExW(2, env, &n) && !n && !env[0], 10);
    for (U i = 0; i < count; ++i)
        note((unsigned char)ascii[i]);
    done();
}
