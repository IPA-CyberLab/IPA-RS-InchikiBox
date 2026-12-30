// Record retry estimates independently from the returned prefix.
#include "../normforms/api.h"
static void limits(int form, W c) {
    static const int lengths[] = {1, 2, 3, 4, 5, 6, 7, 8, 16, 32, 100};
    static const int capacities[] = {1, 2, 3, 4, 5, 7, 9, 16};
    W s[101], out[18];
    for (D i = 0; i < COUNT(s); i++)
        s[i] = c;
    for (D i = 0; i < COUNT(lengths); i++) {
        for (D j = 0; j < COUNT(capacities); j++) {
            int capacity = capacities[j];
            out[capacity] = 0xabcd;
            SetLastError(Marker);
            int result = NormalizeString(form, s, lengths[i], out, capacity);
            D error = GetLastError();
            CHECK(out[capacity] == 0xabcd, 1);
            note((result < 0 && error == 122) || (result > 0 && error == 0) ? (D)result
                                                                            : 0x40000000u | error);
        }
    }
    check_form(form, s, 100);
    check_form(form, s, 1);
    finish();
}
