#include "../normforms/api.h"
static W input[1025];
void start(void) {
    static const int lengths[] = {1, 2, 3, 4, 5, 9, 16, 40, 127, 1024, -1};
    static const int forms[] = {NFC, NFD, NFKC, NFKD};
    for (D i = 0; i < 1024; i++)
        input[i] = 'x';
    for (D i = 0; i < COUNT(lengths); i++)
        for (D j = 0; j < COUNT(forms); j++) {
            SetLastError(Marker);
            note(NormalizeString(forms[j], input, lengths[i], 0, 0));
            note(GetLastError());
        }
    check_form(NFC, input, -1);
    check_form(NFD, input, 0);
    check_form(NFKC, L"\xff76\xff9e", -1);
    finish();
}
