// Only ask for the private, uninstalled class. Never open devices or
// report machine names, identifiers or buffer contents from Windows.
#include "../pathslots/output.h"
typedef unsigned char B;
API D CM_Get_Device_Interface_List_SizeW(D *, const B *, const W *, D);
API D CM_Get_Device_Interface_List_SizeA(D *, const B *, const char *, D);
API D CM_Get_Device_Interface_ListW(const B *, const W *, W *, D, D);
API D CM_Get_Device_Interface_ListA(const B *, const char *, char *, D, D);
static const B id[16] = {0xf4, 0x6c, 0x2e, 0x6c, 0xd4, 0xa9, 0x2c, 0x4a,
                         0x80, 0xc1, 0xfd, 0x74, 0x28, 0x4f, 0x64, 0xf7};
static const D caps[] = {0, 1, 2, 3};
static void emit(D size, D count, D result, D first, D second, D third) {
    if (pos)
        append("/");
    number(size);
    append(",");
    number(count);
    append(",");
    number(result);
    append(",");
    number(first);
    number(second);
    number(third);
}
static void trial(D flags, D cap, D filter) {
    W w[4] = {7, 7, 7, 7};
    char a[4] = {7, 7, 7, 7};
    const W *pw = filter == 2 ? L"ROOT\\INCHIKI\\0000" : filter ? L"" : 0;
    const char *pa = filter == 2 ? "ROOT\\INCHIKI\\0000" : filter ? "" : 0;
    D n = 91, r = CM_Get_Device_Interface_List_SizeW(&n, id, pw, flags);
    D list = CM_Get_Device_Interface_ListW(id, pw, w, cap, flags);
    CHECK(w[3] == 7, 1);
    emit(r, n, list, !w[0], !w[1], !w[2]);
    n = 91;
    r = CM_Get_Device_Interface_List_SizeA(&n, id, pa, flags);
    list = CM_Get_Device_Interface_ListA(id, pa, a, cap, flags);
    CHECK(a[3] == 7, 2);
    emit(r, n, list, !a[0], !a[1], !a[2]);
}
void start(void) {
    for (D i = 0; i < sizeof caps / sizeof caps[0]; ++i)
        trial(0, caps[i], 0);
    trial(1, 3, 0);
    trial(2, 3, 0);
    trial(0, 3, 1);
    trial(0, 3, 2);
    finish(0);
}
