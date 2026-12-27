#include "../argvfirst/api.h"
static W module[520];
void start(void) {
    U n = GetModuleFileNameW(0, module, COUNT(module));
    CHECK(n && n < COUNT(module), 6);
    int count = 0;
    W **empty = split(L"", &count);
    note(count);
    note(equal16(module, empty[0]));
    W **cmd = split(GetCommandLineW(), &count);
    note(count == 1);
    note(equal16(module, cmd[0]));
    note(empty != cmd);
    CHECK(!LocalFree(empty), 7);
    note(equal16(module, cmd[0]));
    CHECK(!LocalFree(cmd), 8);
    observe(L"試験.exe \"青い 空\" ㍻ 𠮷野 \t\"\"");
    observe(L"p a\nb\rc　d");
    observe(L"p a\t\tb\tc");
    done();
}
