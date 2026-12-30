// Vary the shared prefix and the comparison count. The caller checks
// the actual values returned, including the case of a leading NUL.
#include "../ucrtdll/api.h"
API int strcmp(const char *, const char *);
API int strncmp(const char *, const char *, Q);
API int _stricmp(const char *, const char *);
API int _strnicmp(const char *, const char *, Q);
API int wcscmp(const W *, const W *);
API int wcsncmp(const W *, const W *, Q);
static void pair(D prefix, D x, D y) {
    char a[97], b[97];
    W c[97], d[97];
    for (D i = 0; i < prefix; i++) {
        a[i] = b[i] = 'A';
        c[i] = d[i] = 0x307e;
    }
    c[prefix] = x;
    d[prefix] = y;
    a[prefix] = (char)x;
    b[prefix] = (char)y;
    a[prefix + 1] = b[prefix + 1] = 0;
    c[prefix + 1] = d[prefix + 1] = 0;
    note(strcmp(a, b));
    note(strncmp(a, b, prefix));
    note(strncmp(a, b, prefix + 1));
    note(strncmp(a, b, COUNT(a)));
    note(_stricmp(a, b));
    note(_strnicmp(a, b, prefix + 1));
    note(wcscmp(c, d));
    note(wcsncmp(c, d, prefix + 1));
    note(wcsncmp(c, d, COUNT(c)));
}
void start(void) {
    pair(0, 'A', 'z');
    pair(1, 0xff, 1);
    pair(7, 0x7f, 0x9a);
    pair(8, 0x3070, 0x9752);
    pair(15, 0xe100, 0x3042);
    pair(16, 0x03e9, 0x306b);
    pair(31, 0x9000, 0x1000);
    pair(32, 'z', 'A');
    pair(63, 0, 0x98);
    pair(94, 0x80, 'X');
    finish();
}
