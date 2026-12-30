// Private Linux fixtures only. Compare the guest's original enumeration
// with the extended API on the same snapshot, regardless of object order.
typedef void *H;
typedef unsigned int D;
typedef unsigned short W;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API H GetStdHandle(D);
API int WriteFile(H, const void *, D, D *, H);
API D MsiEnumProductsW(D, W *);
API D MsiEnumComponentsW(D, W *);
#include "../msienumex/imports.h"
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static W product[39], old[4][39], guid[40], out[40], sid[2];
static char str[40], user[2], lower[39];
static const W missing[] = L"{4856D021-71BA-4993-97F1-87AFE1A382FC}";
static int same(const W *a, const W *b) {
    for (D i = 0; i < 39; i++)
        if (a[i] != b[i])
            return 0;
    return !b[38];
}
static int equal8(const char *s, const W *v) {
    for (D i = 0; i < 39; i++)
        if ((unsigned char)s[i] != v[i])
            return 0;
    return !v[38];
}
static void narrow(const W *s) {
    for (D i = 0; i < 39; i++)
        lower[i] = (char)(s[i] >= 'A' && s[i] <= 'F' ? s[i] + 32 : s[i]);
}
static void finish(D count) {
    char c = (char)('0' + count);
    D n;
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &n, 0) && n == 1, 1);
    ExitProcess(0);
}
static void check_product(void) {
    D n = 1, ctx = 99;
    guid[39] = sid[0] = sid[1] = 4321;
    CHECK(!MsiEnumProductsExW(0, 0, 7, 0, guid, &ctx, sid, &n), 10);
    CHECK(!n && !sid[0] && sid[1] == 4321 && ctx == 4 && same(guid, product) && guid[39] == 4321,
          11);
    CHECK(MsiEnumProductsExW(0, 0, 7, 1, guid, &ctx, sid, &n) == 259, 12);
    narrow(product);
    str[39] = user[0] = user[1] = '?';
    n = 1;
    CHECK(!MsiEnumProductsExA(lower, 0, 4, 0, str, 0, user, &n), 13);
    CHECK(!n && !user[0] && user[1] == '?' && equal8(str, product) && str[39] == '?', 14);
    CHECK(!MsiEnumProductsExW(product, 0, 4, 0, 0, 0, 0, 0), 15);
    n = 19;
    CHECK(!MsiEnumProductsExA(0, "s-1-1-0", 7, 0, 0, 0, 0, &n) && !n, 16);
    sid[0] = 'X';
    CHECK(MsiEnumProductsExW(0, 0, 4, 0, guid, &ctx, sid, &n) == 234 && !n && sid[0] == 'X', 17);
    CHECK(MsiEnumProductsExW(0, 0, 4, 0, guid, &ctx, sid, 0) == 87, 18);
    CHECK(MsiEnumProductsExW(0, L"S-1-5-18", 4, 0, 0, 0, 0, 0) == 87, 19);
    CHECK(MsiEnumProductsExW(0, 0, 3, 0, guid, 0, 0, 0) == 259, 20);
    CHECK(MsiEnumProductsExW(missing, 0, 4, 0, guid, 0, 0, 0) == 259, 21);
}
static D check_components(void) {
    D count = 0, seen = 0;
    for (; count < 4; count++) {
        D rc = MsiEnumComponentsW(count, old[count]);
        if (rc == 259)
            break;
        CHECK(!rc, 22);
    }
    CHECK(count > 0 && count < 4, 23);
    for (D i = 0; i < count; ++i) {
        D n = 1, ctx = 99;
        guid[39] = sid[0] = sid[1] = 4321;
        CHECK(!MsiEnumComponentsExW(0, 4, i, guid, &ctx, sid, &n), 24);
        CHECK(ctx == 4 && !n && !sid[0] && sid[1] == 4321 && guid[39] == 4321, 25);
        D k = 0;
        while (k < count && !same(guid, old[k]))
            k++;
        CHECK(k < count && !(seen & (1u << k)), 26);
        seen |= 1u << k;
        n = 1;
        str[39] = user[0] = user[1] = '?';
        CHECK(!MsiEnumComponentsExA(0, 7, i, str, 0, user, &n), 27);
        CHECK(equal8(str, guid) && str[39] == '?' && !n && !user[0] && user[1] == '?', 28);
        narrow(guid);
        ctx = 99;
        n = 1;
        CHECK(!MsiEnumClientsExA(lower, 0, 4, 0, str, &ctx, user, &n), 29);
        CHECK(equal8(str, product) && !n && !user[0] && ctx == 4, 30);
        CHECK(MsiEnumClientsExA(lower, 0, 4, 1, str, 0, 0, 0) == 259, 31);
        ctx = 99;
        n = 88;
        CHECK(!MsiEnumClientsExW(guid, 0, 7, 0, out, &ctx, 0, &n), 32);
        CHECK(same(out, product) && ctx == 4 && !n, 33);
        CHECK(MsiEnumClientsExW(guid, 0, 3, 0, out, 0, 0, 0) == 259, 34);
    }
    CHECK(MsiEnumComponentsExW(0, 4, count, guid, 0, 0, 0) == 259, 35);
    CHECK(MsiEnumComponentsExA(0, 0, 0, str, 0, 0, 0) == 87, 36);
    CHECK(MsiEnumComponentsExW(0, 8, 0, guid, 0, 0, 0) == 87, 37);
    CHECK(MsiEnumComponentsExW(0, 7, 0, 0, 0, sid, 0) == 87, 38);
    CHECK(MsiEnumClientsExW(missing, 0, 4, 0, out, 0, 0, 0) == 259, 39);
    return count;
}
void start(void) {
    D rc = MsiEnumProductsW(0, product);
    if (rc == 259) {
        D n = 1, ctx = 99;
        sid[0] = '?';
        CHECK(MsiEnumProductsExW(0, 0, 7, 0, guid, &ctx, sid, &n) == 259, 2);
        CHECK(MsiEnumComponentsExA(0, 4, 0, str, &ctx, 0, &n) == 259, 3);
        CHECK(sid[0] == '?' && ctx == 99 && n == 1, 4);
        finish(0);
    }
    CHECK(!rc, 5);
    check_product();
    finish(check_components());
}
