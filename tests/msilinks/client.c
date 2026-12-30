// Linux fixture only. The test supplies a fresh virtual volume containing
// at most one of our two products. Never run on a populated reference OS.
typedef unsigned D;
typedef unsigned short W;
typedef void *H;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API H GetStdHandle(D);
API int WriteFile(H, const void *, D, D *, H);
API D MsiEnumComponentsW(D, W *);
API D MsiEnumComponentsA(D, char *);
API D MsiEnumProductsW(D, W *);
#define CHECK(expr, code)                                                                          \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
#include "../msilookup/imports.h"
static const W keys[][39] = {
    L"{166E8884-B96D-4A01-80F2-0EB841CCD024}", L"{2D21CF4E-052B-4D41-88EF-C1F2835A1DE5}",
    L"{3CD7E1AC-124E-4DA3-A4EF-CFBE276BED93}", L"{75DC7036-2CE2-40D0-B0EA-FCE0EBE1CE41}"};
static W product[39];
static char id[39];
static int same(const W *a, const W *b) {
    for (D i = 0; i < 128; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static int same8(const char *a, const W *b) {
    for (D i = 0; i < 128; i++) {
        if ((unsigned char)a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static void send(const char *s) {
    D n = 0, done;
    while (s[n])
        ++n;
    CHECK(WriteFile(GetStdHandle(-11), s, n, &done, 0) && done == n, 2);
    ExitProcess(0);
}
static int component(const W *code, const char *small) {
    W value[128];
    char bytes[128];
    CHECK(!MsiEnumClientsW(code, 0, value) && same(value, product), 20);
    CHECK(!MsiEnumClientsA(small, 0, bytes) && same8(bytes, product), 21);
    CHECK(MsiEnumClientsA(small, 1, bytes) == 259, 22);
    CHECK(!MsiGetProductCodeA(small, bytes) && same8(bytes, product), 23);
    CHECK(!MsiGetProductCodeW(code, value) && same(value, product), 24);
    int state = 0;
    CHECK(!MsiQueryComponentStateW(product, 0, 4, code, &state) && state == 3, 25);
    state = 0;
    CHECK(!MsiQueryComponentStateA(id, 0, 4, small, &state) && state == 3, 26);
    CHECK(MsiQueryComponentStateA(id, 0, 1, small, &state) == 1605, 27);
    CHECK(MsiQueryComponentStateW(product, L"S-1-5-18", 4, code, &state) == 87, 28);
    D n = 128;
    int present = MsiLocateComponentW(code, value, &n);
    CHECK((present == 3 || present == 2) && n > 0 && n < 128 && !value[n], 29);
    D len = 128;
    CHECK(MsiLocateComponentA(small, bytes, &len) == present && len == n && same8(bytes, value),
          30);
    len = 128;
    CHECK(MsiGetComponentPathExA(id, small, 0, 4, bytes, &len) == present && len == n &&
              same8(bytes, value),
          31);
    len = 2;
    CHECK(MsiGetComponentPathExW(product, code, 0, 4, value, &len) == -3 && len == n, 32);
    len = 128;
    CHECK(MsiGetComponentPathExW(product, code, 0, 4, value, &len) == present && len == n &&
              same8(bytes, value),
          33);
    D k = 0;
    while (k < 4 && !same(keys[k], code))
        k++;
    CHECK(k < 4, 34);
    if (k < 2)
        CHECK(same(value, L"C:\\Inchiki\\GuestApp\\job.exe") && present == 3, 35);
    if (k == 2)
        CHECK(same(value, L"C:\\Inchiki\\GuestApp\\Note.txt") && present == 3, 36);
    if (k == 3)
        CHECK(same(value, L"C:\\Inchiki\\GuestApp\\Pending\\"), 37);
    return present == 2 ? 4 : (int)k;
}
void start(void) {
    D status = MsiEnumProductsW(0, product);
    W text[128], parent[39];
    char bytes[128], up[39];
    if (status == 259) {
        CHECK(MsiEnumComponentsW(0, text) == 259 && MsiEnumComponentsA(0, bytes) == 259, 3);
        CHECK(MsiEnumClientsW(keys[0], 0, text) == 1607 &&
                  MsiGetProductCodeW(keys[1], text) == 1607,
              4);
        send("empty");
    }
    CHECK(!status, 5);
    for (D i = 0; i < 39; i++)
        id[i] = (char)product[i];
    D n = 128;
    CHECK(!MsiGetProductInfoExA(id, 0, 4, "VersionString", bytes, &n) && n == 5 &&
              same8(bytes, L"1.2.3"),
          6);
    CHECK(!MsiGetProductInfoExW(product, 0, 4, L"Publisher", 0, &n) && n == 10, 7);
    CHECK(MsiGetProductInfoExA(id, 0, 2, "Publisher", 0, &n) == 1605, 8);
    CHECK(MsiGetProductInfoExW(product, 0, 4, L"missing", 0, &n) == 1608, 9);
    D features = 0;
    int extras = 0;
    for (D i = 0; i < 3; i++) {
        D result = MsiEnumFeaturesW(product, i, text, parent);
        CHECK(MsiEnumFeaturesA(id, i, bytes, up) == result, 10);
        if (result == 259)
            break;
        CHECK(!result && same8(bytes, text) && same8(up, parent), 11);
        int state = 0, c = 0;
        CHECK(!MsiQueryFeatureStateExW(product, 0, 4, text, &state), 12);
        CHECK(!MsiQueryFeatureStateExA(id, 0, 4, bytes, &c) && c == state, 13);
        if (same(text, L"Main")) {
            CHECK(!parent[0] && state == 3 && !(features & 1), 14);
            features |= 1;
        } else {
            CHECK(same(text, L"Extras") && same(parent, L"Main") && (state == 2 || state == 3) &&
                      !(features & 2),
                  15);
            features |= 2;
            extras = state;
        }
    }
    CHECK(features & 1, 16);
    int bad = 0;
    CHECK(MsiQueryFeatureStateExW(product, 0, 4, L"main", &bad) == 1606, 17);
    D seen = 0;
    for (D i = 0; i < 4; i++) {
        D result = MsiEnumComponentsW(i, text);
        CHECK(MsiEnumComponentsA(i, bytes) == result, 18);
        if (result == 259)
            break;
        CHECK(!result && same8(bytes, text), 19);
        D mask = 1u << component(text, bytes);
        CHECK(!(seen & mask), 38);
        seen |= mask;
    }
    CHECK((seen & 3) == 1 || (seen & 3) == 2, 39);
    seen &= ~3u;
    CHECK(!!(seen & 4) == (extras == 3), 40);
    if (!extras) {
        CHECK(!seen, 41);
        send("main");
    }
    CHECK((seen & 24) == 8 || (seen & 24) == 16, 42);
    if (extras == 2)
        send(seen & 8 ? "main + folder" : "main + missing");
    send(seen & 8 ? "main + extras + folder" : "main + extras + missing");
}
