#include "../imgpath/api.h"
typedef struct {
    U size;
    unsigned char reserved[100];
} Startup;
_Static_assert(sizeof(Startup) == 104, "Windows startup info");
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
API W *GetCommandLineW(void);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API U WaitForSingleObject(H, U);
API U ResumeThread(H);
API int GetExitCodeProcess(H, U *);
static W image[512], path[1024], device[1024];
static char ascii[1024], second[1024];
static W command[] = L"ibox-img-child";
void start(void) {
    if (equal(GetCommandLineW(), command))
        ExitProcess(53);
    U n = GetModuleFileNameW(0, image, COUNT(image));
    U m = GetModuleFileNameA(0, ascii, COUNT(ascii));
    U d = K32GetProcessImageFileNameW(GetCurrentProcess(), device, COUNT(device));
    CHECK(n && n < COUNT(image) && m && m < COUNT(ascii) && d && d < COUNT(device), 1);
    Startup si = {.size = sizeof si};
    Child c;
    CHECK(CreateProcessW(image, command, 0, 0, 0, 4, 0, 0, &si, &c), 2);
    U x = COUNT(path);
    OBS(!!QueryFullProcessImageNameW(c.process, 0, path, &x));
    note(n == x && same_text(image, path, 2 * (n + 1)));
    x = COUNT(second);
    OBS(!!QueryFullProcessImageNameA(c.process, 0, second, &x));
    note(m == x && same_text(ascii, second, m + 1));
    path[0] = 0;
    OBS(K32GetModuleFileNameExW(c.process, 0, path, COUNT(path)) == n);
    note(same_text(path, image, 2 * (n + 1)));
    second[0] = 0;
    OBS(K32GetModuleFileNameExA(c.process, 0, second, COUNT(second)) == m);
    note(same_text(second, ascii, m + 1));
    x = COUNT(path);
    OBS(!!QueryFullProcessImageNameW(c.process, 1, path, &x));
    note(d == x && same_text(path, device, 2 * (d + 1)));
    path[0] = 0;
    OBS(K32GetProcessImageFileNameW(c.process, path, COUNT(path)) == d);
    note(same_text(path, device, 2 * (d + 1)));
    OBS(!!GetProcessHandleCount(c.process, &x));
    x = COUNT(path);
    OBS(!!QueryFullProcessImageNameW(c.thread, 0, path, &x));
    OBS(!!GetProcessHandleCount(c.thread, &x));
    CHECK(ResumeThread(c.thread) == 1 && !WaitForSingleObject(c.process, 4000), 3);
    U code;
    CHECK(GetExitCodeProcess(c.process, &code) && code == 53, 4);
    x = COUNT(path);
    OBS(!!QueryFullProcessImageNameW(c.process, 0, path, &x));
    note(x == n && same_text(path, image, 2 * (n + 1)));
    x = 0x51515151;
    OBS(!!GetProcessHandleCount(c.process, &x));
    note(x == 0);
    CHECK(CloseHandle(c.thread) && CloseHandle(c.process), 5);
    x = COUNT(path);
    OBS(!!QueryFullProcessImageNameW(c.process, 0, path, &x));
    OBS(!!GetProcessHandleCount(c.process, &x));
    done();
}
