// Observe independent DOS errors and ownership of copies, including
// failed in-place growth. Avoid relying on a particular heap address.
#include "../ucrtdll/api.h"
API H malloc(Q);
API void free(H);
API int *_errno(void);
API D *__doserrno(void);
API int _get_doserrno(D *);
API int _set_doserrno(D);
API char *_strdup(const char *);
API W *_wcsdup(const W *);
API Q _msize(H);
API H _expand(H, Q);
API H CreateThread(H, Q, D (*)(H), H, D, D *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
static void errors(D value) {
    D copy = 0;
    *_errno() = 83;
    note(_set_doserrno(value));
    note(*__doserrno());
    note(_get_doserrno(&copy));
    note(copy);
    note(*_errno());
}
static D worker(H address) {
    note(__doserrno() != address);
    note(*__doserrno());
    errors(0xabcd);
    return 0;
}
static void duplicates(void) {
    char text[] = "New file";
    W name[] = L"編集\U0001f4dd";
    char *a = _strdup(text);
    W *b = _wcsdup(name);
    CHECK(a && b && a != text && b != name, 2);
    note(_msize(a) >= sizeof text);
    note(_msize(b) >= sizeof name);
    text[0] = '?';
    name[0] = 0;
    for (unsigned i = 0; i < COUNT(text); i++)
        note(a[i]);
    for (unsigned i = 0; i < COUNT(name); i++)
        note(b[i]);
    free(a);
    free(b);
}
static void resize(Q size) {
    Byte *p = malloc(size);
    CHECK(p, 3);
    p[0] = 0x4f;
    p[size - 1] = 0x1c;
    note(_msize(p) >= size);
    *_errno() = 66;
    Byte *same = _expand(p, size);
    note(same == p);
    note(*_errno());
    note(p[0]);
    note(p[size - 1]);
    *_errno() = 67;
    Byte *failed = _expand(p, ~0ull);
    CHECK(!failed, 4);
    note(*_errno());
    note(p[0]);
    note(p[size - 1]);
    note(_msize(p) >= size);
    // Shrinking a small block can leave it in its old size class.
    Byte *small = _expand(p, size / 2);
    CHECK(!small || small == p, 5);
    note(small != 0);
    note(_msize(p) >= size / 2);
    note(p[0]);
    // Reacquire the larger region only when the allocator permits it.
    Byte *grown = _expand(p, size);
    note(grown == 0 || grown == p);
    note(!grown || _msize(p) >= size);
    note(p[0]);
    free(p);
}
void start(void) {
    errors(0x12345678);
    D *cell = __doserrno();
    H thread = CreateThread(0, 0, worker, cell, 0, 0);
    CHECK(thread && !WaitForSingleObject(thread, 0xffffffff) && CloseHandle(thread), 1);
    note(__doserrno() == cell);
    note(*cell);
    duplicates();
    resize(35);
    resize(32768);
    finish();
}
