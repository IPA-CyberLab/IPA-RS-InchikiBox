// Only our explicit local child. Inspect the full Windows status at the
// parent boundary, independently from the host's eight-bit shell status.
typedef unsigned D;
typedef unsigned short W;
typedef void *H;
typedef struct {
    D size;
    unsigned char zero[100];
} Startup;
typedef struct {
    H process, thread;
    D pid, tid;
} Child;
#define API __declspec(dllimport)
API int CreateProcessW(const W *, W *, H, H, int, D, H, const W *, Startup *, Child *);
API D WaitForSingleObject(H, D);
API int GetExitCodeProcess(H, D *);
API int GetExitCodeThread(H, D *);
API int CloseHandle(H);
API __declspec(noreturn) void ExitProcess(D);
static W command[] = L"stop.exe normal";
void start(void) {
    Startup startup = {sizeof(startup), {0}};
    Child c;
    if (!CreateProcessW(L"stop.exe", command, 0, 0, 0, 0, 0, 0, &startup, &c))
        ExitProcess(1);
    if (WaitForSingleObject(c.process, 5000) != 0 || WaitForSingleObject(c.thread, 5000) != 0)
        ExitProcess(2);
    D process = 0, thread = 0;
    if (!GetExitCodeProcess(c.process, &process) || process != 0xc0000409)
        ExitProcess(3);
    if (!GetExitCodeThread(c.thread, &thread) || thread != process)
        ExitProcess(4);
    if (!CloseHandle(c.thread) || !CloseHandle(c.process))
        ExitProcess(5);
    ExitProcess(0);
}
