// This probe belongs to a private, single-product application volume.
#include "../msimanagedinit/api.h"
API D MsiGetProductInfoExW(const W *, const W *, D, const W *, W *, D *);
API D MsiGetProductInfoExA(const char *, const char *, D, const char *, char *, D *);
API D MsiEnumProductsExW(const W *, const W *, D, D, W *, D *, W *, D *);
void start(void) {
    W id[39], property[3] = {0x4242, 0x4242, 0x4242};
    char text[39], prop[3] = {'?', '?', '?'};
    D elevated[2] = {12345, 54321}, context = 0;
    CHECK(MsiIsProductElevatedW(0, elevated) == 87 &&
              MsiIsProductElevatedW(L"bad", elevated) == 87 &&
              MsiIsProductElevatedW(unseen, 0) == 87,
          1);
    CHECK(MsiIsProductElevatedW(unseen, elevated) == 1605 && elevated[0] == 12345 &&
              elevated[1] == 54321,
          2);
    D r = MsiEnumProductsExW(0, 0, 7, 0, id, &context, 0, 0);
    if (r == 259) {
        append("none");
        finish(0);
    }
    CHECK(!r && context == 4, 3);
    narrow(text, id);
    CHECK(!MsiIsProductElevatedW(id, elevated) && elevated[0] == 1 && elevated[1] == 54321, 4);
    elevated[0] = 12345;
    CHECK(!MsiIsProductElevatedA(text, elevated) && elevated[0] == 1 && elevated[1] == 54321, 5);
    D n = 0;
    CHECK(!MsiGetProductInfoW(id, L"AssignmentType", 0, &n) && n == 1, 6);
    CHECK(MsiGetProductInfoA(text, "AssignmentType", prop, &n) == 234 && n == 1 && prop[2] == '?',
          7);
    n = 2;
    CHECK(!MsiGetProductInfoExW(id, 0, context, L"AssignmentType", property, &n) && n == 1 &&
              property[0] == '1' && !property[1] && property[2] == 0x4242,
          8);
    n = 2;
    CHECK(!MsiGetProductInfoExA(text, 0, context, "AssignmentType", prop, &n) && n == 1 &&
              prop[0] == '1' && !prop[1] && prop[2] == '?',
          9);
    CHECK(MsiGetProductInfoExW(id, 0, 1, L"AssignmentType", property, &n) == 1605, 10);
    CHECK(MsiGetProductInfoExW(id, 0, 2, L"AssignmentType", property, &n) == 1605, 11);
    CHECK(MsiGetProductInfoExA(text, "", 4, "AssignmentType", prop, &n) == 87, 12);
    number(context);
    append(",");
    number(elevated[0]);
    append(",");
    number(property[0] - '0');
    finish(0);
}
