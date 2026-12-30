// The only launch target is another copy of this self-test selected by
// the harness. All input and output paths are on its private volume.
#include "../linkfile/api.h"
typedef struct {
    U size, mask;
    H owner;
    const void *verb, *file, *parameters, *directory;
    int show;
    H instance, idList, className, classes;
    U key;
    H icon, process;
} Request;
typedef struct {
    U size;
    H reserved, desktop, title;
    U dimensions[7], flags;
    W show, count;
    H blob, stream[3];
} Startup;
_Static_assert(sizeof(Request) == 112 && __builtin_offsetof(Request, process) == 104, "execute");
_Static_assert(sizeof(Startup) == 104 && __builtin_offsetof(Startup, show) == 64, "startup");
API const W *GetCommandLineW(void);
API W **CommandLineToArgvW(const W *, int *);
API H LocalFree(H);
API U GetModuleFileNameW(H, W *, U);
API int ShellExecuteExW(Request *);
API int ShellExecuteExA(Request *);
API int GetProcessHandleCount(H, U *);
API H GetCurrentProcess(void);
API int GetExitCodeProcess(H, U *);
API U GetCurrentDirectoryW(U, W *);
API int CreateDirectoryW(const W *, H);
API void GetStartupInfoW(Startup *);
#define HOME L"C:\\Inchiki\\"
#define FOLDER HOME L"作業"
#ifndef PROGRAM_NAME
#define PROGRAM_NAME L"Note Pad.exe"
#endif
#define PROGRAM HOME PROGRAM_NAME
#define LINK HOME L"日本.lnk"
#define ARGUMENTS L"--project \"日本 の 記録\" \"\" 42"
static U handles(void) {
    U n;
    CHECK(GetProcessHandleCount(GetCurrentProcess(), &n), 11);
    return n;
}
static void child(void) {
    W cwd[260];
    CHECK(GetCurrentDirectoryW(260, cwd) && equal(cwd, FOLDER), 41);
    CHECK(equal(GetCommandLineW(), L"\"" PROGRAM L"\" " ARGUMENTS), 42);
    int argc = 0;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    CHECK(argv && argc == 5 && equal(argv[0], PROGRAM) && equal(argv[1], L"--project"), 43);
    CHECK(equal(argv[2], L"日本 の 記録") && !*argv[3] && equal(argv[4], L"42") && !LocalFree(argv),
          44);
    Startup si;
    GetStartupInfoW(&si);
    CHECK((si.flags & 1) && si.show == 7, 45);
    ExitProcess(73);
}
static void save_to(FileLink *p, const W *name) {
    CHECK(!p->v->save(p, name, 1) && !p->v->complete(p, 0), 13);
}
static void prepare(void) {
    CHECK(CreateDirectoryW(FOLDER, 0), 12);
    FileLink *p;
    Link *w;
    CHECK(!CoCreateInstance(&link_class, 0, 1, &file_iid, &p), 14);
    CHECK(!p->v->query(p, &link_iid, &w), 15);
    CHECK(!w->v->set_path(w, PROGRAM) && !w->v->set_args(w, ARGUMENTS), 16);
    CHECK(!w->v->set_dir(w, FOLDER) && !w->v->set_show(w, 7), 17);
#ifdef ANSI_TARGET
    Narrow *a;
    W text[260];
    char ansi[260];
    CHECK(!p->v->query(p, &narrow_iid, &a), 61);
    CHECK(!a->v->path(a, ansi, 260, 0, 0) && match(ansi, ANSI_TARGET), 62);
    CHECK(!w->v->set_path(w, HOME L"Temp.exe") && !a->v->set_path(a, ANSI_TARGET), 63);
    CHECK(!w->v->path(w, text, 260, 0, 4) && equal(text, PROGRAM), 64);
    CHECK(w->v->set_path(w, HOME L"%VAR%.exe") == 0x80004001, 65);
    CHECK(w->v->set_path(w, HOME L"\U00020000.exe") == 0x80004001, 66);
    CHECK(!w->v->path(w, text, 260, 0, 0) && equal(text, PROGRAM), 67);
#endif
    save_to(p, LINK);
#ifdef ANSI_TARGET
    CHECK(!w->v->set_path(w, HOME L"Temp.exe") && !p->v->load(p, LINK, 0), 68);
    CHECK(!a->v->path(a, ansi, 260, 0, 4) && match(ansi, ANSI_TARGET), 69);
    CHECK(!w->v->path(w, text, 260, 0, 0) && equal(text, PROGRAM), 70);
    a->v->release(a);
#endif
    CHECK(!w->v->set_dir(w, HOME L"未作成"), 18);
    save_to(p, HOME L"BadDir.lnk");
    CHECK(!w->v->set_dir(w, FOLDER) && !w->v->set_path(w, HOME L"Other\\" PROGRAM_NAME), 19);
    save_to(p, HOME L"Other.lnk");
    CHECK(!w->v->set_path(w, HOME L"Other.lnk"), 20);
    save_to(p, HOME L"Nested.lnk");
    w->v->release(w);
    CHECK(!p->v->release(p), 21);
    H h = CreateFileW(HOME L"Empty.lnk", 0x40000000, 0, 0, 1, 0, 0);
    CHECK(h != (H) ~(Q)0 && CloseHandle(h), 22);
}
static void reject(const W *name, const W *parameters, U status, Q legacy, U where) {
    U n = handles();
    Request r = {.size = sizeof r,
                 .mask = 0x540,
                 .file = name,
                 .parameters = parameters,
                 .show = 1,
                 .process = (H)1};
    CHECK(!ShellExecuteExW(&r) && GetLastError() == status && (Q)r.instance == legacy && !r.process,
          where);
    CHECK(handles() == n, 23);
}
static void run(int wide) {
    U before = handles();
    reject(L"Other.lnk", 0, 2, 2, 24);
    reject(L"Nested.lnk", 0, 1155, 31, 25);
    reject(L"BadDir.lnk", 0, 267, 3, 26);
    reject(L"Empty.lnk", 0, 193, 11, 27);
    reject(LINK, L"extra", 87, 5, 28);
    H h = CreateFileW(LINK, 0x80000000, 0, 0, 3, 0, 0);
    CHECK(h != (H) ~(Q)0, 29);
    reject(LINK, 0, 32, 26, 30);
    CHECK(CloseHandle(h), 31);
    Request r = {.size = sizeof r, .mask = 0x540, .show = 1};
    if (wide) {
        r.verb = L"open";
        r.file = L"日本.LNK";
        CHECK(ShellExecuteExW(&r), 32);
    } else {
        r.file = "C:\\Inchiki\\\x93\xfa\x96\x7b.lnk";
        CHECK(ShellExecuteExA(&r), 33);
    }
    CHECK((Q)r.instance > 32 && r.process && handles() == before + 1, 34);
    CHECK(!WaitForSingleObject(r.process, 5000), 35);
    U code;
    CHECK(GetExitCodeProcess(r.process, &code) && CloseHandle(r.process), 36);
    CHECK(code == 73, code ? code : 37);
    CHECK(handles() == before, 38);
}
void start(void) {
    W path[260];
    CHECK(GetModuleFileNameW(0, path, 260), 10);
    if (equal(path, PROGRAM))
        child();
    int count = 0;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 2, 51);
    int init = equal(argv[1], L"prepare"), wide = equal(argv[1], L"wide");
    CHECK(init || wide || equal(argv[1], L"ansi"), 52);
    CHECK(!LocalFree(argv) && !CoInitializeEx(0, 2), 53);
    if (init)
        prepare();
    else
        run(wide);
    CoUninitialize();
    U n;
    CHECK(WriteFile(GetStdHandle(-11),
                    init   ? "SET"
                    : wide ? "W73"
                           : "A73",
                    3, &n, 0) &&
              n == 3,
          54);
    ExitProcess(0);
}
