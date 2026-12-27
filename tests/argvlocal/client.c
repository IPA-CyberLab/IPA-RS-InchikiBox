// Arguments from the Linux harness only. No host path may appear here.
#include "../argvfirst/api.h"
static W module[260];
void start(void) {
    U n = GetModuleFileNameW(0, module, COUNT(module));
    CHECK(n > 11 && n < 260, 6);
    for (U j = 0; j < 556; ++j) {
        int count;
        W **v = split(GetCommandLineW(), &count);
        CHECK(count == 5 && equal16(v[0], module), 7);
        CHECK(equal16(v[1], L"二 人") && equal16(v[2], L""), 8);
        CHECK(equal16(v[3], L"文\"字") && equal16(v[4], L"𠮷野"), 9);
        v[0][0] = 'X';
        v[1][0] = 'Y';
        CHECK(!LocalFree(v), 10);
    }
    note(1);
    done();
}
