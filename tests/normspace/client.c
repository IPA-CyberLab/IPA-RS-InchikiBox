// Vary counted input lengths and pass an explicit zero-capacity output.
#include "../normforms/api.h"
static W input[32769], guard;
void start(void) {
    static const int lengths[] = {6, 7, 8, 10, 15, 20, 30, 50, 64, 256, 32768};
    static const int forms[] = {NFC, NFD, NFKC, NFKD};
    for (D i = 0; i < 32768; i++)
        input[i] = i % 2 ? 0x3099 : 0x304b;
    guard = Marker;
    for (D i = 0; i < COUNT(lengths); i++)
        for (D j = 0; j < COUNT(forms); j++) {
            SetLastError(Marker);
            note(NormalizeString(forms[j], input, lengths[i], &guard, 0));
            note(GetLastError());
        }
    note(guard);
    check_form(NFC, input, 32768);
    check_form(NFD, input, 32768);
    finish();
}
