// Multi-unit expansions interspersed with starters, odd and even truncation.
#include "../normforms/api.h"
void start(void) {
    static const int sizes[] = {1, 2, 3, 4, 5, 8, 11, 15, 27, 57, 99};
    static const int caps[] = {1, 2, 3, 4, 5, 8, 13, 24};
    static const W cycle[] = {0xfb03, 'Z', 0x304c, 0x212b, 'X', 0xac01, 0xfdfa};
    W input[100], output[26];
    for (D i = 0; i < COUNT(input); i++)
        input[i] = cycle[i % COUNT(cycle)];
    for (D i = 0; i < COUNT(sizes); i++) {
        for (D j = 0; j < COUNT(caps); j++) {
            int n = caps[j];
            output[n] = Marker;
            SetLastError(Marker);
            int result = NormalizeString(NFKD, input, sizes[i], output, n);
            D error = GetLastError();
            CHECK(output[n] == Marker, 1);
            note((result < 0 && error == 122) || (result > 0 && !error) ? (D)result
                                                                        : 0x40000000u | error);
        }
    }
    check_form(NFKD, input, 99);
    check_form(NFC, input, 99);
    finish();
}
