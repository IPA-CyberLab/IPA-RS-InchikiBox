// Private read-only catalog only. The original installation disk is absent.
#include "../msisourceinit/api.h"
static int matchW(const W *a, const W *b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static int matchA(const char *a, const char *b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
void start(void) {
    W code[39], dest[13];
    char id[39], buf[13];
    D n = 0;
    CHECK(!MsiEnumProductsW(0, code), 1);
    narrow(id, code);
    CHECK(!MsiSourceListGetInfoW(code, 0, Machine, Product, L"PackageName", 0, &n) && n == 11, 2);
    dest[11] = 0x55aa;
    CHECK(MsiSourceListGetInfoW(code, 0, Machine, Product, L"PackageName", dest, &n) == 234 &&
              n == 11 && dest[11] == 0x55aa,
          3);
    n = 12;
    dest[12] = 0x66aa;
    CHECK(!MsiSourceListGetInfoW(code, 0, Machine, Product, L"PackageName", dest, &n) && n == 11 &&
              dest[12] == 0x66aa && matchW(dest, L"Package.msi"),
          4);
    n = 12;
    buf[12] = '!';
    CHECK(!MsiSourceListGetInfoA(id, 0, Machine, Product, "PackageName", buf, &n) && n == 11 &&
              buf[12] == '!' && matchA(buf, "Package.msi"),
          5);
    CHECK(!MsiSourceListGetInfoA(id, 0, Machine, Product, "LastUsedType", 0, 0), 6);
    n = 2;
    CHECK(!MsiSourceListGetInfoA(id, 0, Machine, Product, "LastUsedType", buf, &n) && n == 1 &&
              matchA(buf, "m"),
          7);
    n = 4;
    CHECK(!MsiSourceListGetInfoW(code, 0, Machine, Product, L"LastUsedSource", dest, &n) &&
              n == 3 && matchW(dest, L"D:\\"),
          8);
    n = 1;
    CHECK(!MsiSourceListGetInfoA(id, 0, Machine, Product, "MediaPackagePath", buf, &n) && !n &&
              !buf[0],
          9);
    n = 5;
    buf[0] = '!';
    dest[0] = 0x7777;
    CHECK(MsiSourceListGetInfoA(id, 0, Machine, Product, "SourceThatDoesNotExist", buf, &n) == 1608,
          10);
    CHECK(MsiSourceListGetInfoW(code, 0, Machine, Network, L"PackageName", dest, &n) == 87, 11);
    CHECK(MsiSourceListGetInfoA(id, 0, Machine, Product, "PackageName", buf, 0) == 87, 12);
    CHECK(MsiSourceListGetInfoW(code, L"S-1-5-18", Machine, Product, L"PackageName", dest, &n) ==
              87,
          13);
    CHECK(MsiSourceListGetInfoW(code, 0, 1, Product, L"LastUsedSource", dest, &n) == 1605, 14);
    CHECK(MsiSourceListGetInfoW(code, 0, 2, Product, L"LastUsedSource", dest, &n) == 1605, 15);
    CHECK(MsiSourceListEnumSourcesA(id, 0, Machine, Network, 0, buf, &n) == 259, 16);
    CHECK(MsiSourceListEnumSourcesW(code, 0, Machine, URL, 0, dest, &n) == 259, 17);
    CHECK(MsiSourceListEnumSourcesW(code, 0, Machine, 4, 0, dest, &n) == 87, 18);
    CHECK(MsiSourceListEnumSourcesA(id, 0, Machine, URL, 0, buf, 0) == 87, 19);
    CHECK(n == 5 && buf[0] == '!' && dest[0] == 0x7777, 20);
    append("media context=");
    number(Machine);
    finish(0);
}
