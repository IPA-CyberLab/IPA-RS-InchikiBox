// Return the actual signed results, for a full comparison and one ending
// immediately after the differing byte. Keep all bytes in initialized
// arrays and include a NUL terminator in every string.
#include "../ucrtdll/api.h"
API int strncmp(const char *, const char *, Q);
static _Alignas(16) char left[128], right[128];
static void run(D i, D la, D rb, int full) {
    char *a = left + la, *b = right + rb;
    for (D j = 0; j < i; j++)
        a[j] = b[j] = 'P';
    a[i] = 'z';
    b[i] = 'A';
    a[i + 1] = b[i + 1] = 0;
    note(strncmp(a, b, full ? 96 : i + 1));
}
void start(void) {
    static const D lengths[] = {0, 1, 2, 3, 4, 6, 7, 8, 9, 15, 16, 17, 23, 31, 32};
    for (D i = 0; i < COUNT(lengths); i++) {
        run(lengths[i], 0, 0, 0);
        run(lengths[i], 0, 0, 1);
        run(lengths[i], 1, 1, 0);
        run(lengths[i], 1, 1, 1);
        run(lengths[i], 0, 1, 0);
        run(lengths[i], 0, 1, 1);
    }
    finish();
}
