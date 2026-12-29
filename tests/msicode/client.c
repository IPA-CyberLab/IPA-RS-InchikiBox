// Only emit a complete canonical package identifier. This is not a
// signature check and cannot establish authorization by itself.
#include "../msipkg/output.h"
void start(void) {
    D info = 0;
    CHECK(!MsiGetSummaryInformationW(0, L"D:\\Package.msi", 0, &info), 10);
    D n = 39, type;
    W code[39];
    CHECK(!MsiSummaryInfoGetPropertyW(info, 9, &type, 0, 0, code, &n), 11);
    CHECK(type == 30 && n == 38 && !code[n] && code[0] == '{' && code[37] == '}', 12);
    for (D i = 1; i < 37; i++) {
        D c = code[i];
        if (i == 9 || i == 14 || i == 19 || i == 24)
            CHECK(c == '-', 13);
        else
            CHECK((c >= 'A' && c <= 'F') || (c >= '0' && c <= '9'), 14);
    }
    CHECK(!MsiCloseHandle(info), 15);
    for (D i = 0; i < n; i++)
        out[pos++] = code[i];
    finish(0);
}
