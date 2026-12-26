// Capture bytes at the lower copy boundary. Observe exactly 96 bytes per
// call. A fresh sentinel tail separates the written part from retained data.
#include "../editor/windows.h"
API H GetStdHandle(U);
API U GetModuleFileNameW(H, W *, U);
API int GetFileVersionInfoW(const W *, U, U, H);
static W path[260];
static unsigned char data[128];
void start(void) {
    static const U sizes[] = {92, 100, 108, 128};
    if (!GetModuleFileNameW(0, path, 260))
        ExitProcess(1);
    for (U i = 0; i < 4; i++) {
        for (U j = 0; j < sizeof data; j++)
            data[j] = 0x55;
        GetFileVersionInfoW(path, 0, sizes[i], data);
        U n;
        if (!WriteFile(GetStdHandle(-11), data, 96, &n, 0) || n != 96)
            ExitProcess(2);
    }
    ExitProcess(0);
}
