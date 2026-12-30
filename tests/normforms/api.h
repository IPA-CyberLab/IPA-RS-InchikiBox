#include "../ucrtdll/api.h"
API D GetLastError(void);
API void SetLastError(D);
API int NormalizeString(int, const W *, int, W *, int);
API int IsNormalizedString(int, const W *, int);
enum { NFC = 1, NFD = 2, NFKC = 5, NFKD = 6, Marker = 0x1234 };
static void check_form(int form, const W *s, int n) {
    SetLastError(Marker);
    note(IsNormalizedString(form, s, n));
    note(GetLastError());
}
