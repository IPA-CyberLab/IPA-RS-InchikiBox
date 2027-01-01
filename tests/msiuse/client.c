#include "api.h"
API D GetLastError(void);
void start(void) {
    W id[39];
    char product[39];
    CHECK(!MsiEnumProductsW(0, id), 1);
    narrow(product, id);
    CHECK(MsiUseFeatureExA(product, "Main", 1, 0) == -2, 2);
    CHECK(MsiUseFeatureExW(id, L"Main", 0, 1) == -2, 3);
    CHECK(MsiUseFeatureW(id, L"main") == -1, 4);
    CHECK(MsiUseFeatureA("invalid", "Main") == -2, 5);
    int state = MsiUseFeatureW(id, L"Main");
    if (state == -1 && GetLastError() == 5)
        ExitProcess(12);
    CHECK(state == 3, 6);
    CHECK(MsiUseFeatureA(product, "Main") == 3, 7);
    CHECK(MsiUseFeatureExW(id, L"Main", 0, 0) == 3, 8);
    CHECK(MsiUseFeatureExA(product, "Main", (D)-2, 0) == 3, 9);
    ExitProcess(0);
}
