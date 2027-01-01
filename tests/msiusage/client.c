// The reader never marks a feature as used. Verify 4-byte and 2-byte stores
// and compare with the local calendar without returning a host date.
#include "../msiuse/api.h"
#include "../msipkg/report.h"
API void GetLocalTime(W *);
static W today(void) {
    W s[8];
    GetLocalTime(s);
    return ((s[0] - 1980) << 9) | (s[1] << 5) | s[3];
}
void start(void) {
    W id[39];
    D state = MsiEnumProductsW(0, id);
    if (state == 259) {
        append("empty");
        finish(0);
    }
    CHECK(!state, 1);
    char product[39];
    narrow(product, id);
    D n[2] = {0x87654321, 0x98765432};
    W d[2] = {0xabc, 0xdef};
    CHECK(MsiGetFeatureUsageA(product, "main", n, d) == 1603, 2);
    CHECK(n[0] == 0x87654321 && d[0] == 0xabc, 3);
    D rc = MsiGetFeatureUsageW(id, L"Main", n, d);
    CHECK(n[1] == 0x98765432 && d[1] == 0xdef, 4);
    if (rc == 1603) {
        CHECK(n[0] == 0x87654321 && d[0] == 0xabc, 5);
        append("unused");
    } else {
        CHECK(!rc && n[0] && d[0], 6);
        D count = n[0];
        W day = d[0];
        n[0] = d[0] = 0;
        CHECK(!MsiGetFeatureUsageA(product, "Main", n, d), 7);
        CHECK(n[0] == count && d[0] == day && n[1] == 0x98765432 && d[1] == 0xdef, 8);
        number(count);
        append(day == today() ? " today" : " earlier");
    }
    finish(0);
}
