#include "../normforms/api.h"
static void test(int form, const W *s, int n, int capacity) {
    W out[12];
    for (D i = 0; i < COUNT(out); i++)
        out[i] = 0xaaaa;
    SetLastError(Marker);
    note(NormalizeString(form, s, n, out, capacity));
    note(GetLastError());
    for (D i = 0; i < 6; i++)
        note(out[i]);
    check_form(form, s, n);
}
