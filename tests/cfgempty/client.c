// Only private class GUIDs and a private enumerator\device ID. No service
// filter, host hardware enumeration or inspection of any returned IDs.
#include "../pathslots/output.h"
API D CM_Get_Device_ID_List_SizeA(D *, const char *, D);
API D CM_Get_Device_ID_List_SizeW(D *, const W *, D);
API D CM_Get_Device_ID_ListA(const char *, char *, D, D);
API D CM_Get_Device_ID_ListW(const W *, W *, D, D);
static void emit(D sized, D length, D listed, D empty) {
    if (pos)
        append("/");
    number(sized);
    append(",");
    number(length);
    append(",");
    number(listed);
    append(",");
    number(empty);
}
static void trial(const char *filter, D flags, D capacity) {
    W wide[64];
    W output[5] = {7, 7, 7, 7, 7};
    char bytes[5] = {7, 7, 7, 7, 7};
    for (D i = 0;; i++) {
        CHECK(i < 64, 1);
        wide[i] = filter[i];
        if (!wide[i])
            break;
    }
    D n = 91, code = CM_Get_Device_ID_List_SizeA(&n, filter, flags);
    D rc = CM_Get_Device_ID_ListA(filter, bytes, capacity, flags);
    emit(code, n, rc, !bytes[0]);
    n = 91;
    code = CM_Get_Device_ID_List_SizeW(&n, wide, flags);
    rc = CM_Get_Device_ID_ListW(wide, output, capacity, flags);
    emit(code, n, rc, !output[0]);
    CHECK(bytes[capacity] == 7 && output[capacity] == 7, 2);
}
void start(void) {
    static const char setup[] = "{407A6F75-92E0-4C75-B1CD-BE56294126D7}";
    trial(setup, 512, 4);
    trial(setup, 768, 1);
    trial(setup, 512, 0);
    trial("ROOT\\INCHIKI", 1, 4);
    trial("ROOT\\INCHIKI", 257, 1);
    trial("ROOT\\INCHIKI", 257, 0);
    finish(0);
}
