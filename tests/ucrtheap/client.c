// Exercise static API-set imports, the named module, and distinct
// per-thread data in two CRTs. Never inspect another process.
#include "../ucrtdll/api.h"
API H malloc(Q);
API H calloc(Q, Q);
API H realloc(H, Q);
API H _recalloc(H, Q, Q);
API Q _msize(H);
API void free(H);
API int *_errno(void);
API int _get_errno(int *);
API int _set_errno(int);
API D *__doserrno(void);
API int _get_doserrno(D *);
API int _set_doserrno(D);
API char *_strdup(const char *);
API W *_wcsdup(const W *);
API H CreateThread(H, Q, D (*)(H), H, D, D *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API W *GetCommandLineW(void);
typedef int *(*Errno)(void);
typedef void (*Release)(H);
static Errno legacy_errno;
static int *main_error;
static D *main_dos;
static volatile D thread_result;
static D worker(H param) {
    CHECK(param == main_error, 5);
    int *here = _errno();
    D *dos = __doserrno();
    CHECK(here != main_error && dos != main_dos && here != legacy_errno(), 6);
    CHECK(_set_errno(77) == 0 && _set_doserrno(28) == 0, 7);
    *legacy_errno() = 51;
    thread_result = *here == 77 && *dos == 28 && *legacy_errno() == 51;
    return 0;
}
static void errors(void) {
    main_error = _errno();
    main_dos = __doserrno();
    int *other = legacy_errno();
    note(main_error != other);
    note(_set_errno(108));
    note(_set_doserrno(224));
    *other = 301;
    note(*main_error);
    note(*main_dos);
    int value;
    D status;
    note(_get_errno(&value));
    note(value);
    note(_get_doserrno(&status));
    note(status);
    H thread = CreateThread(0, 0, worker, main_error, 0, 0);
    CHECK(thread && WaitForSingleObject(thread, 5000) == 0 && CloseHandle(thread), 4);
    note(thread_result);
    note(*main_error);
    note(*main_dos);
    note(*other);
}
static void memory(void) {
    Byte *p = calloc(9, 7);
    CHECK(p, 11);
    note(((Q)p & 15) == 0);
    note(_msize(p) >= 63);
    D total = 0;
    for (unsigned i = 0; i < 63; ++i) {
        total += p[i];
        p[i] = i + 1;
    }
    note(total);
    H neighbor = malloc(19);
    CHECK(neighbor, 12);
    p = realloc(p, 125);
    CHECK(p, 13);
    for (unsigned i = 0; i < 63; ++i)
        CHECK(p[i] == i + 1, 14);
    for (unsigned i = 63; i < 125; ++i)
        p[i] = 3;
    Q old = _msize(p);
    CHECK(old >= 125, 15);
    p = _recalloc(p, 8, 128);
    CHECK(p, 16);
    total = 0;
    for (Q i = old; i < 1024; ++i)
        total += p[i];
    note(total);
    note(p[0] + p[62] + p[124]);
    p = realloc(p, 24);
    CHECK(p, 17);
    note(p[23]);
    note(realloc(p, 0) == 0);
    free(neighbor);
    p = realloc(0, 14);
    note(p != 0);
    free(p);
    free(0);
    p = malloc(0);
    note(p != 0);
    free(p);
    char *s = _strdup("Inchiki");
    W *w = _wcsdup(L"日本語の窓");
    CHECK(s && w, 19);
    note(s[0] + s[6] + s[7]);
    note(w[2]);
    note(w[4]);
    note(w[5]);
    w[0] = 43;
    note(w[0]);
    free(w);
    free(s);
}
void start(void) {
    H m = LoadLibraryW(L"msvcrt.dll");
    CHECK(m, 1);
    legacy_errno = (Errno)GetProcAddress(m, "_errno");
    CHECK(legacy_errno, 2);
    W *cmd = GetCommandLineW();
    while (*cmd)
        cmd++;
    // Explicit Linux-only validation modes. A normal Windows invocation
    // never receives a suffix and never performs an invalid free.
    if (cmd[-1] == '!') {
        Release wrong = (Release)GetProcAddress(m, "free");
        CHECK(wrong, 31);
        H p = malloc(12);
        CHECK(p, 32);
        wrong(p);
        ExitProcess(33);
    }
    if (cmd[-1] == '+') {
        Byte *p = malloc(4);
        CHECK(p, 34);
        p[0] = 81;
        CHECK(!_recalloc(p, ((Q)1 << 63) + 1, 2) && *_errno() == 12 && *p == 81, 35);
        free(p);
        ExitProcess(0);
    }
    errors();
    memory();
    CHECK(FreeLibrary(m), 3);
    finish();
}
