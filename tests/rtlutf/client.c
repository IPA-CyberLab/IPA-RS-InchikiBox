#include "../rtlstrings/api.h"
static const W jp[] = {0x41, 0x65e5, 0xd83d, 0xde80, 0x42, 0};
static const B bytes[] = {0x41, 0xe6, 0x97, 0xa5, 0xf0, 0x9f, 0x9a, 0x80, 0x42, 0};
static const W malformed[] = {0x61, 0xd800, 0x62, 0xdc00};
static const B bad[] = {0xf0, 0x9f, 0x82, 0x41, 0xe3, 0x81, 0xff};
static const B overlong[] = {0xc0, 0xaf, 0xed, 0xa0, 0x80, 0xf5, 0xff};
static W buffer[16];
static void convert(U encode, const void *src, U len, U cap) {
    for (U i = 0; i < 16; i++)
        buffer[i] = 0x5a5a;
    H dest = cap == 100 ? 0 : buffer;
    if (!dest)
        cap = 0;
    U n = 0xaaaa;
    U status = encode ? RtlUnicodeToUTF8N(dest, cap, &n, src, len)
                      : RtlUTF8ToUnicodeN(dest, cap, &n, src, len);
    note(status);
    note(n);
    U stamp = 0;
    for (U i = 0; i < 16; i++)
        stamp = stamp * 37 + buffer[i];
    note(stamp);
    note(buffer[0]);
}
void start(void) {
    SetLastError(0x6abc);
    convert(1, jp, sizeof jp, 100);
    convert(1, jp, sizeof jp, 16);
    convert(1, jp, sizeof jp, 2);
    convert(1, jp, sizeof jp, 7);
    convert(1, jp, sizeof jp, 8);
    convert(1, jp, sizeof jp, 0);
    convert(1, jp, 5, 8);
    convert(1, jp, 5, 100);
    convert(1, malformed, sizeof malformed, 16);
    convert(1, malformed, sizeof malformed, 100);
    convert(1, 0, 0, 100);
    convert(0, bytes, sizeof bytes, 100);
    convert(0, bytes, sizeof bytes, 14);
    convert(0, bytes, sizeof bytes, 3);
    convert(0, bytes, sizeof bytes, 6);
    convert(0, bytes, sizeof bytes, 8);
    convert(0, bytes, sizeof bytes, 0);
    convert(0, bad, sizeof bad, 24);
    convert(0, bad, sizeof bad, 100);
    convert(0, overlong, sizeof overlong, 24);
    convert(0, overlong, sizeof overlong, 100);
    convert(0, 0, 0, 100);
    note(RtlUnicodeToUTF8N(0, 0, 0, jp, 2));
    note(RtlUTF8ToUnicodeN(0, 0, 0, bytes, 2));
    note(GetLastError());
    finish();
}
