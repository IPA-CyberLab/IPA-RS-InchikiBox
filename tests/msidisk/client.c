// Private, preinstalled catalog only. Header template and individual disk
// caption deliberately differ. A probe without a media row cannot pass.
#include "../msidiskinit/api.h"
static int wide(const W *a, const W *b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static int ansi(const char *a, const char *b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
void start(void) {
    W code[39], label[2], prompt[10];
    char id[39], tag[2], msg[10];
    D disk = 0, n = 0, m = 0;
    CHECK(!MsiEnumProductsW(0, code), 1);
    narrow(id, code);
    CHECK(!MsiSourceListEnumMediaDisksW(code, 0, Machine, Product, 0, &disk, 0, &n, 0, &m) &&
              disk == 1 && n == 0,
          2);
    if (!m) {
        CHECK(!MsiSourceListEnumMediaDisksA(id, 0, Machine, Product, 0, 0, 0, 0, 0, &m) && !m, 3);
        CHECK(MsiSourceListGetInfoW(code, 0, Machine, Product, L"DiskPrompt", 0, &n) == 1608, 4);
        append("no prompt");
        finish(0);
    }
    CHECK(m == 8, 5);
    label[0] = '?';
    label[1] = 0x5566;
    prompt[8] = 0x6677;
    n = 1;
    CHECK(MsiSourceListEnumMediaDisksW(code, 0, Machine, Product, 0, &disk, label, &n, prompt,
                                       &m) == 234 &&
              n == 0 && m == 8 && prompt[8] == 0x6677 && label[1] == 0x5566,
          6);
    n = 1;
    m = 9;
    prompt[9] = 0x7766;
    CHECK(
        !MsiSourceListEnumMediaDisksW(code, 0, Machine, Product, 0, &disk, label, &n, prompt, &m) &&
            !n && !label[0] && label[1] == 0x5566 && m == 8 && wide(prompt, L"Disk one") &&
            prompt[9] == 0x7766,
        7);
    n = 1;
    m = 9;
    tag[0] = '?';
    tag[1] = '!';
    msg[9] = '%';
    disk = 0;
    CHECK(!MsiSourceListEnumMediaDisksA(id, 0, Machine, Product, 0, &disk, tag, &n, msg, &m) &&
              !n && !tag[0] && tag[1] == '!' && m == 8 && ansi(msg, "Disk one") && msg[9] == '%' &&
              disk == 1,
          8);
    CHECK(!MsiSourceListGetInfoW(code, 0, Machine, Product, L"DiskPrompt", prompt, &m) && m == 7 &&
              wide(prompt, L"Box [1]"),
          9);
    m = 8;
    CHECK(!MsiSourceListGetInfoA(id, 0, Machine, Product, "DiskPrompt", msg, &m) && m == 7 &&
              ansi(msg, "Box [1]"),
          10);
    CHECK(!MsiSourceListEnumMediaDisksA(id, 0, Machine, Product, 0, 0, 0, 0, 0, 0), 11);
    n = 1;
    m = 9;
    disk = 112233;
    CHECK(MsiSourceListEnumMediaDisksW(code, 0, Machine, Product, 1, &disk, label, &n, prompt,
                                       &m) == 259,
          12);
    CHECK(MsiSourceListEnumMediaDisksA(id, 0, Machine, Product, 0, &disk, tag, 0, msg, &m) == 87,
          13);
    CHECK(MsiSourceListEnumMediaDisksW(code, 0, Machine, Product, 0, &disk, label, &n, prompt, 0) ==
              87,
          14);
    CHECK(MsiSourceListEnumMediaDisksA(id, 0, 2, Product, 0, &disk, tag, &n, msg, &m) == 1605, 15);
    CHECK(n == 1 && m == 9 && disk == 112233 && ansi(msg, "Box [1]") && wide(prompt, L"Box [1]"),
          16);
    for (D i = 0; i < 8; i++) {
        CHECK(!MsiSourceListEnumMediaDisksW(code, 0, Machine, Product, 0, &disk, 0, 0, 0, 0) &&
                  disk == 1,
              17);
    }
    number(disk);
    append(" Disk one");
    finish(0);
}
