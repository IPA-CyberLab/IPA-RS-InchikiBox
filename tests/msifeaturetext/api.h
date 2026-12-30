#include "../msilevel/api.h"
API D GetLastError(void);
// Distinguish Win32 file close (step 12 in create), MSI close (61),
// and fixture removal (62). Retain the low step byte on both hosts.
static void finish_feature_trace(D *record, D count, D status, const W *path) {
    CoUninitialize();
    if (!DeleteFileW(path) && !status)
        status = (GetLastError() << 8) | 62;
    record[95] = count;
    D sent = 0;
    CHECK(WriteFile(GetStdHandle(-11), record, 384, &sent, 0) && sent == 384, 63);
    ExitProcess(status);
}
API D MsiGetFeatureInfoW(D, const W *, D *, W *, D *, W *, D *);
API D MsiGetFeatureInfoA(D, const char *, D *, char *, D *, char *, D *);
