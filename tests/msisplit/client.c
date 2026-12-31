// A fresh client inspects only the fixture's machine-context registration.
// Report feature and component states separately, with the resolved key path.
#include "../msirec/api.h"
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
API D MsiEnumProductsW(D, W *);
API int MsiQueryFeatureStateW(const W *, const W *);
API D MsiQueryComponentStateW(const W *, const W *, D, const W *, int *);
API int MsiGetComponentPathW(const W *, const W *, W *, D *);
static const W file[] = L"{3CD7E1AC-124E-4DA3-A4EF-CFBE276BED93}";
static const W note[] = L"C:\\Inchiki\\GuestApp\\Note.txt";
void start(void) {
    CHECK(private_profile(), 6);
    W product[39], path[128];
    CHECK(!MsiEnumProductsW(0, product), 1);
    int extras = MsiQueryFeatureStateW(product, L"Extras");
    CHECK(extras == 2 || extras == 3, 2);
    int state = 0;
    D status = MsiQueryComponentStateW(product, 0, 4, file, &state);
    D n = 128;
    int key = MsiGetComponentPathW(product, file, path, &n);
    if (!status) {
        CHECK(state == 3 && key == 3, 3);
        CHECK(n == sizeof(note) / 2 - 1 && same(path, note), 4);
    } else
        CHECK(status == 1607 && key == -1, 5);
    append("Extras=");
    number(extras);
    append(" Addendum=");
    number(status ? status : (D)state);
    append(key == 3 ? " Note.txt" : " unknown");
    finish(0);
}
