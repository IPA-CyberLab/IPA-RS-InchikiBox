#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/shelllink.h"
#define TEXT(x) ((LinkString){u##x, sizeof(u##x) / 2 - 1})
#define CHECK(x) do { if (!(x)) quit(__LINE__); } while (0)
void boot(void) {
    LocalShortcut link = {
        .target = TEXT("C:\\Inchiki\\Launch\\client.exe"),
        .description = TEXT("試験用リンク"),
        .working = TEXT("C:\\Inchiki\\Launch"),
        .arguments = TEXT("--title \"日本語\""),
        .icon = TEXT("C:\\Inchiki\\Icons\\badge.ico"),
        .size = 13579, .serial = 0x1234abcd, .show = 1};
    u8 block[1024];
    memset(block, 0xda, sizeof block);
    unsigned len = shortcut_write(block, sizeof block, &link);
    CHECK(len > 200 && len < sizeof block && block[len] == 0xda);
    CHECK(decode(block, 4) == 76 && decode(block + 20, 4) == 0xf6);
    CHECK(decode(block + 52, 4) == 13579 && decode(block + 60, 4) == 1);
    const u8 *info = block + 76;
    unsigned n = decode(info, 4);
    CHECK(decode(info + 4, 4) == 36 && decode(info + 8, 4) == 1);
    CHECK(decode(info + 12, 4) == 36 && decode(info + 16, 4) == 53);
    CHECK(decode(info + 44, 4) == link.serial);
    CHECK(decode(info + 24, 4) == 54 + link.target.n);
    CHECK(decode(info + 28, 4) == 55 + link.target.n);
    CHECK(decode(info + 32, 4) + 2 == n);
    for (unsigned i = 0; i < link.target.n; i++) {
        CHECK(info[53 + i] == link.target.p[i]);
        CHECK(decode(info + 55 + link.target.n + 2 * i, 2) == link.target.p[i]);
    }
    CHECK(decode(info + n, 2) == link.description.n);
    CHECK(decode(block + len - 4, 4) == 0);
    u8 scratch[1024];
    memset(scratch, 0xab, sizeof scratch);
    for (unsigned i = 0; i < len; i++)
        CHECK(!shortcut_write(scratch, i, &link));
    for (unsigned i = 0; i < sizeof scratch; i++)
        CHECK(scratch[i] == 0xab);
    CHECK(shortcut_write(scratch, len, &link) == len);
    link.icon = link.arguments = link.description = link.working = (LinkString){0};
    CHECK(shortcut_write(scratch, sizeof scratch, &link) == 76 + n + 4);
    CHECK(decode(scratch + 20, 4) == 0x82);
    link.show = 2;
    CHECK(!shortcut_write(scratch, sizeof scratch, &link));
    link.show = 7;
    link.hotkey = 65536;
    CHECK(!shortcut_write(scratch, sizeof scratch, &link));
    link.hotkey = 0;
    link.description = (LinkString){(u16[]){0xd800}, 1};
    CHECK(!shortcut_write(scratch, sizeof scratch, &link));
    link.description = TEXT("ok");
    LinkString bad[] = {TEXT("C:\\dir\\..\\file.txt"), TEXT("\\\\server\\share"),
                        TEXT("D:\\dir\\file"), TEXT("C:\\dir\\\\file"),
                        TEXT("C:\\dir\\file:sub"), TEXT("C:\\dir\\file. "),
                        TEXT("C:\\folder\\"), TEXT("C:\\日.exe"), TEXT("C:\\a\0b")};
    for (unsigned i = 0; i < sizeof bad / sizeof(*bad); i++) {
        link.target = bad[i];
        CHECK(!shortcut_write(scratch, sizeof scratch, &link));
    }
    char hex[2049];
    for (unsigned i = 0; i < len; i++) {
        hex[2 * i] = "0123456789abcdef"[block[i] >> 4];
        hex[2 * i + 1] = "0123456789abcdef"[block[i] & 15];
    }
    hex[2 * len] = '\n';
    CHECK(call(Write, 1, hex, 2 * len + 1) == (long)(2 * len + 1));
    quit(0);
}
