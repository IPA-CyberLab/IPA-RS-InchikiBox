// Only the synthetic product in our scoped test volume. Inspect both
// the feature registration and the live directory after a restart.
#include "../msipkg/output.h"
API int MsiGetComponentPathW(const W *, const W *, W *, D *);
API int MsiQueryFeatureStateW(const W *, const W *);
API D MsiEnumProductsW(D, W *);
API int RemoveDirectoryW(const W *);
static const W folder[] = L"{75DC7036-2CE2-40D0-B0EA-FCE0EBE1CE41}";
static const W file[] = L"{3CD7E1AC-124E-4DA3-A4EF-CFBE276BED93}";
static const W empty[] = L"C:\\Inchiki\\GuestApp\\Pending\\";
static const W note[] = L"C:\\Inchiki\\GuestApp\\Note.txt";
void start(void) {
    W id[39], path[128];
    CHECK(!MsiEnumProductsW(0, id), 10);
    int extras = MsiQueryFeatureStateW(id, L"Extras");
    CHECK(extras == 2 || extras == 3, 11);
    D n = 128;
    int state = MsiGetComponentPathW(id, file, path, &n);
    if (extras == 3)
        CHECK(state == 3 && n == sizeof(note) / 2 - 1 && same(path, note), 12);
    else
        CHECK(state == -1, 13);
    n = 128;
    state = MsiGetComponentPathW(id, folder, path, &n);
    CHECK(state == 3 || state == 2, 14);
    CHECK(n == sizeof(empty) / 2 - 1 && same(path, empty), 15);
    CHECK(MsiGetComponentPathW(id, folder, 0, 0) == state, 16);
    append("extras=");
    number(extras);
    append(" key=");
    number(state);
    if (private_profile()) {
        CHECK(state == 3 && RemoveDirectoryW(path), 17);
        CHECK(MsiGetComponentPathW(id, folder, 0, 0) == 2, 18);
        append(" removed");
    }
    finish(0);
}
