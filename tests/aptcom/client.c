// Only initialize and query the caller's COM apartments. Do not activate
// any COM servers on the comparison machines.
typedef unsigned long D;
typedef unsigned long long Q;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API Q CreateThread(void *, Q, D (*)(Q), Q, D, D *);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
API int CloseHandle(Q);
API D CoInitialize(void *);
API D CoInitializeEx(void *, D);
API void CoUninitialize(void);
API D CoGetApartmentType(D *, D *);
static int apartment(D k, D q) {
    D type = 99, qualifier = 99;
    return !CoGetApartmentType(&type, &qualifier) && type == k && qualifier == q;
}
static D peer(Q implicit) {
    if (implicit && !apartment(1, 1))
        return 30;
    if (CoInitializeEx(0, 2))
        return 31;
    if (!apartment(implicit ? 3 : 0, 0))
        return 32;
    if (CoInitialize(0) != 1 || CoInitializeEx(0, 0) != 0x80010106)
        return 33;
    CoUninitialize();
    if (!apartment(implicit ? 3 : 0, 0))
        return 34;
    CoUninitialize();
    return 0;
}
static void thread(D implicit) {
    Q t = CreateThread(0, 0, peer, implicit, 0, 0);
    D status = 99;
    if (!t || WaitForSingleObject(t, 5000) || !GetExitCodeThread(t, &status) || !CloseHandle(t))
        ExitProcess(20);
    if (status)
        ExitProcess(status + 10 * implicit);
}
void start(void) {
    D k = 0, q = 0;
    if (CoGetApartmentType(&k, &q) != 0x800401f0)
        ExitProcess(10);
    if (CoInitialize(0) || !apartment(3, 0))
        ExitProcess(11);
    if (CoInitializeEx(0, 6) != 1 || CoInitializeEx(0, 0) != 0x80010106)
        ExitProcess(12);
    thread(0);
    CoUninitialize();
    if (!apartment(3, 0))
        ExitProcess(13);
    CoUninitialize();
    if (CoInitializeEx(0, 0) || !apartment(1, 0) || CoInitialize(0) != 0x80010106)
        ExitProcess(14);
    thread(1);
    if (!apartment(1, 0))
        ExitProcess(15);
    CoUninitialize();
    if (CoGetApartmentType(&k, &q) != 0x800401f0)
        ExitProcess(16);
    ExitProcess(0);
}
