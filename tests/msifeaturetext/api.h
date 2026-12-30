#include "../msilevel/api.h"
API D GetLastError(void);
// The reference harness checks the private file byte-for-byte and
// removes it after the process exits. The guest performs only queries.
static void finish_feature_trace(D *record, D count, D status) {
    CoUninitialize();
    record[95] = count;
    D sent = 0;
    CHECK(WriteFile(GetStdHandle(-11), record, 384, &sent, 0) && sent == 384, 63);
    ExitProcess(status);
}
API D MsiGetFeatureInfoW(D, const W *, D *, W *, D *, W *, D *);
API D MsiGetFeatureInfoA(D, const char *, D *, char *, D *, char *, D *);
