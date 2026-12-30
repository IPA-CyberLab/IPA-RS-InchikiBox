// Split the signedness question from case folding and unsigned byte order.
// Record actual return values, including any non-unit differences.
#include "../ucrtdll/api.h"
API int _stricmp(const char *, const char *);
API int _strnicmp(const char *, const char *, Q);
API int _memicmp(const void *, const void *, Q);
API int strcmp(const char *, const char *);
API int strncmp(const char *, const char *, Q);
API int memcmp(const void *, const void *, Q);
API int _wcsicmp(const W *, const W *);
API int _wcsnicmp(const W *, const W *, Q);
static void pair(D x, D y) {
    char a[] = {'a', x, 0}, b[] = {'a', y, 0};
    W c[] = {'b', x, 0}, d[] = {'B', y, 0};
    note(_stricmp(a, b));
    note(_strnicmp(a, b, 2));
    note(_memicmp(a, b, 2));
    note(strcmp(a, b));
    note(strncmp(a, b, 2));
    note(memcmp(a, b, 2));
    note(_wcsicmp(c, d));
    note(_wcsnicmp(c, d, 2));
}
void start(void) {
    pair(0xfe, 0x7f);
    pair(0x7f, 0xfe);
    pair(0x80, 0x7f);
    pair(0xff, 0);
    pair(0x80, 0xff);
    pair('A', 'a');
    pair('A', 'Z');
    pair('Z', '[');
    pair('0', 'a');
    pair(0x9000, 0x6000);
    pair(0x6100, 0x9100);
    finish();
}
