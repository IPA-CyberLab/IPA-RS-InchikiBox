#include "probe.h"
void start(void) {
    int count = 0;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 2, 1);
    const W *file = argv[1];
    char narrow[260];
    for (U i = 0;; ++i) {
        CHECK(i < sizeof narrow && file[i] < 128, 2);
        narrow[i] = file[i];
        if (!file[i])
            break;
    }
    init(&dst, 32, -32, 32);
    note(ExtractIconExW(file, -1, 0, 0, 0));
    note(ExtractIconExA(narrow, -1, 0, 0, 0));
    H large[2] = {0}, small[2] = {0};
    note(ExtractIconExW(file, 0, large, small, 2));
    note(!!large[0]);
    note(!!small[0]);
    note(!large[1] && !small[1]);
    if (large[0])
        inspect(large[0]);
    if (small[0])
        inspect(small[0]);
    large[0] = small[0] = 0;
    note(ExtractIconExA(narrow, 0, large, 0, 1));
    if (large[0])
        inspect(large[0]);
    note(ExtractIconExW(file, -17, 0, small, 1));
    if (small[0])
        inspect(small[0]);
    large[0] = 0;
    note(ExtractIconExW(file, 1, large, 0, 1));
    note(!large[0]);
    if (large[0])
        CHECK(DestroyIcon(large[0]), 25);
    close_dc(&dst);
    CHECK(!LocalFree(argv), 26);
    report();
    ExitProcess(0);
}
