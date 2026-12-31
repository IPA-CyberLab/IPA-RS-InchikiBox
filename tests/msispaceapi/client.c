// No raw addresses or drive names in the results. Compare the names
// of documented functions with their numeric exports in this process.
#define IGNORE_MACHINE 0
#include "api.h"
typedef D (*EnumW)(D, const W *, D, int, W *, D *, int *, int *);
typedef D (*EnumA)(D, const char *, D, int, char *, D *, int *, int *);
typedef D (*Verify)(D);
static EnumW wide;
static EnumA narrow;
static void drive(int ansi, int state, D index, D capacity, int missing) {
    W w[18];
    char a[18];
    for (D i = 0; i < 18; ++i)
        w[i] = a[i] = '?';
    D n = capacity;
    int local = 71, temp = 72;
    D status = ansi ? narrow(h, "Documents", index, state, a, &n, &local, &temp)
                    : wide(h, missing ? L"Missing" : L"Documents", index, state, w, &n, &local, &temp);
    field(status);
    field(n);
    field(local);
    field(temp);
    if (ansi)
        for (D i = 0; i < 18; ++i)
            w[i] = a[i];
    field((w[0] == 0) + 2 * (w[0] >= 'A' && w[0] <= 'Z') + 4 * (w[1] == ':') +
          8 * (w[2] == 0) + 16 * (w[capacity] == '?'));
}
static void ready(D result) {
    W val[8];
    D n = 8;
    CHECK(!MsiGetPropertyW(h, L"CostingComplete", val, &n), 18);
    field(result);
    field(n == 1 && val[0] == '1');
    int size = 700;
    field(MsiGetFeatureCostW(h, L"Main", 0, 3, &size));
    field(size);
}
static void inspect(Q module, const W *dir) {
    (void)dir;
    Q p[3];
    p[0] = GetProcAddress(module, "MsiEnumComponentCostsW");
    p[1] = GetProcAddress(module, "MsiEnumComponentCostsA");
    p[2] = GetProcAddress(module, "MsiVerifyDiskSpace");
    D err = GetLastError(), ids[3] = {0};
    for (D i = 1; i <= 512; ++i) {
        Q entry = GetProcAddress(module, (const char *)(Q)i);
        for (D j = 0; j < 3; ++j)
            if (entry && entry == p[j])
                ids[j] = ids[j] ? 65535 : i;
    }
    for (D j = 0; j < 3; ++j)
        field(ids[j]);
    if (!p[0] || !p[1] || !p[2]) {
        field(err);
        return;
    }
    wide = (EnumW)p[0];
    narrow = (EnumA)p[1];
    cost(h);
    drive(0, 3, 0, 16, 0);
    ready(((Verify)p[2])(h));
    drive(0, 3, 0, 16, 0);
    ready(MsiDoActionW(h, L"InstallValidate"));
    drive(0, 3, 0, 16, 0);
    drive(1, 3, 0, 16, 0);
    drive(0, 3, 1, 16, 0);
    drive(0, 3, 0, 16, 1);
    drive(0, 2, 0, 16, 0);
    drive(0, -1, 0, 16, 0);
    drive(0, 4, 0, 16, 0);
    drive(0, 5, 0, 16, 0);
    drive(0, 3, 0, 2, 0);
    drive(1, 3, 0, 1, 0);
    drive(0, 3, 0, 3, 0);
}
