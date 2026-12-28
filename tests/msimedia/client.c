#include "../msipkg/api.h"
API Q GetStdHandle(D);
static char out[200];
static D pos;
static void append(const char *s) {
    while (*s) {
        CHECK(pos < sizeof(out), 90);
        out[pos++] = *s++;
    }
}
static void number(D n) {
    char buf[12];
    unsigned i = sizeof(buf);
    buf[--i] = 0;
    do {
        buf[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    append(buf + i);
}
static void finish(D code) {
    D written = 0;
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 91);
    ExitProcess(code);
}
static void numeric(D info, D prop) {
    D type = 0;
    int value = 0;
    CHECK(!MsiSummaryInfoGetPropertyW(info, prop, &type, &value, 0, 0, 0) && type == 3, 13);
    number(value);
}
void start(void) {
    D info = 0, n = 0, type = 0;
    D status = private_profile() ? MsiGetSummaryInformationA(0, "d:/pAcKaGe.msi", 0, &info)
                                 : MsiGetSummaryInformationW(0, L"D:\\Package.msi", 0, &info);
    if (status) {
        append("MSI error ");
        number(status);
        finish(1);
    }
    CHECK(info && !MsiSummaryInfoGetPropertyCount(info, &n), 10);
    append("count=");
    number(n);
    append(" template=");
    W value[80];
    n = 80;
    CHECK(!MsiSummaryInfoGetPropertyW(info, 7, &type, 0, 0, value, &n) && type == 30 && n < 80, 11);
    for (D i = 0; i < n; i++) {
        W c = value[i];
        CHECK((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  c == ';' || c == ',',
              12);
        out[pos++] = c;
    }
    append(" page=");
    numeric(info, 14);
    append(" word=");
    numeric(info, 15);
    CHECK(!MsiCloseHandle(info), 14);
    finish(0);
}
