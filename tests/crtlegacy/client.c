// This process loads two different runtimes. Only public entry points
// are used to check which exit list, stream and thread handle is active.
#include "../ucrtdll/api.h"
typedef void (*Action)(void);
typedef int (*Hook)(void);
typedef int (*Recover)(Q);
API int atexit(Action);
API Hook _onexit(Hook);
API void _cexit(void);
API void _c_exit(void);
API __declspec(noreturn) void exit(int);
API __declspec(noreturn) void _exit(int);
API int _crt_atexit(Action);
API H _beginthreadex(H, D, D (*)(H), H, D, D *);
API H _beginthread(void (*)(H), D, H);
API __declspec(noreturn) void _endthread(void);
API __declspec(noreturn) void _endthreadex(D);
API const W *GetCommandLineW(void);
API int GetExitCodeThread(H, D *);
API D WaitForSingleObject(H, D);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API H CreateFileW(const W *, D, D, H, D, D, H);
API int ReadFile(H, void *, D, D *, H);
API int DeleteFileW(const W *);
API int CloseHandle(H);
API int *_errno(void);
API int _set_new_mode(int);
API Recover _set_new_handler(Recover);
API Recover _query_new_handler(void);
API Action _get_purecall_handler(void);
API Action _set_purecall_handler(Action);
API H malloc(Q);
API void free(H);
API H realloc(H, Q);
API H _fsopen(const char *, const char *, int);
API Q fwrite(const void *, Q, Q, H);
API int fflush(H);
API int fclose(H);
API int *__p__commode(void);
static H reserve, signal;
static D attempts;
static Q request;
static unsigned marker;
static int recover(Q bytes) {
    CHECK(bytes == request, 30);
    attempts++;
    if (!reserve)
        return 0;
    free(reserve);
    reserve = 0;
    return 1;
}
static void memory(void) {
    CHECK(!(_query_new_handler()) && !_set_new_handler(recover) && _query_new_handler() == recover,
          31);
    *_errno() = 0;
    reserve = malloc(160 * 1024);
    CHECK(reserve, 32);
    request = 960 * 1024;
    CHECK(!malloc(request) && !attempts && *_errno() == 12, 33);
    CHECK(!_set_new_mode(1), 34);
    H p = malloc(request);
    CHECK(p && attempts == 1 && !reserve, 35);
    *(Byte *)p = 42;
    request = 2 * 1024 * 1024;
    CHECK(!realloc(p, request) && attempts == 2 && *(Byte *)p == 42, 36);
    free(p);
    CHECK(_set_new_mode(0) == 1 && _set_new_handler(0) == recover && !_query_new_handler(), 37);
    ExitProcess(0);
}
static int older(void) {
    note(1);
    return 55;
}
static void newer(void) {
    note(2);
}
static void universal(void) {
    note(3);
}
static void never(void) {
    ExitProcess(38);
}
static void put(char c) {
    D n;
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &n, 0) && n == 1, 39);
}
static void mark(void) {
    put('M');
}
static void other(void) {
    put('U');
}
static void (*cexit_u)(void);
static void files(void) {
    static const W path[] = L"crt-shared.ibq";
    int *global = __p__commode();
    CHECK(global, 40);
    for (int i = 0; i < 3; i++) {
        *global = i ? 0x4000 : 0;
        H file = _fsopen("crt-shared.ibq", i == 0 ? "wbc" : i == 1 ? "wbn" : "wb", 16);
        CHECK(file && fwrite("abc", 1, 3, file) == 3 && !fflush(file), 41);
        if (i < 2)
            CHECK(!fclose(file), 42);
        else {
            _cexit();
            H h = CreateFileW(path, 0x80000000, 3, 0, 3, 0, 0);
            CHECK(h == (H)~0ull, 43);
            cexit_u();
        }
        H h = CreateFileW(path, 0x80000000, 3, 0, 3, 0, 0);
        char b[3];
        D n = 0;
        CHECK(h != (H)~0ull && ReadFile(h, b, 3, &n, 0) && n == 3 && b[0] == 'a' && b[1] == 'b' &&
                  b[2] == 'c',
              44);
        CHECK(CloseHandle(h) && DeleteFileW(path), 45);
    }
    ExitProcess(0);
}
static D worker(H arg) {
    CHECK(arg == &marker, 50);
    _endthreadex(85);
}
static void task(H arg) {
    CHECK(arg == &marker, 51);
    marker = 17;
    CHECK(SetEvent(signal), 52);
    _endthread();
}
static void workers(void) {
    D id = 0, status = 0;
    H h = _beginthreadex(0, 0, worker, &marker, 0, &id);
    CHECK(h && id && !WaitForSingleObject(h, 5000), 53);
    CHECK(GetExitCodeThread(h, &status) && status == 85 && CloseHandle(h), 54);
    signal = CreateEventW(0, 1, 0, 0);
    CHECK(signal && _beginthread(task, 0, &marker) != (H)~0ull, 55);
    CHECK(!WaitForSingleObject(signal, 5000) && marker == 17 && CloseHandle(signal), 56);
    ExitProcess(0);
}
void start(void) {
    const W *p = GetCommandLineW();
    while (*p)
        ++p;
    W op = p[-1];
    H u = LoadLibraryW(L"ucrtbase.dll");
    CHECK(u, 10);
    cexit_u = (Action)GetProcAddress(u, "_cexit");
    CHECK(cexit_u, 11);
    if (op == 'F')
        files();
    if (op == 'N')
        memory();
    if (op == 'T')
        workers();
    if (op == 'E' || op == 'X' || op == 'A') {
        CHECK(!atexit(mark) && !_crt_atexit(other), 57);
        if (op == 'E')
            exit(84);
        if (op == 'X')
            _exit(83);
        _cexit();
        put('!');
        cexit_u();
        ExitProcess(82);
    }
    Action old = _get_purecall_handler();
    note(_set_purecall_handler(never) == old);
    note(_get_purecall_handler() == never);
    note(_set_purecall_handler(old) == never);
    note(_get_purecall_handler() == old);
    note(_onexit(older) == older);
    note(atexit(newer));
    note(_crt_atexit(universal));
    _c_exit();
    note(4);
    _cexit();
    note(5);
    _cexit();
    note(6);
    cexit_u();
    note(7);
    finish();
}
