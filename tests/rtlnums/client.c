#include "../rtlstrings/api.h"
static void parse(const char *s, U base) {
    W text[32];
    U n = 0;
    while (s[n]) {
        text[n] = (B)s[n];
        n++;
    }
    text[n] = '3'; // the UNICODE_STRING does not include this extra digit
    String a = {n * 2, n * 2 + 2, text};
    U value = 0xbeef;
    note(RtlUnicodeStringToInteger(&a, base, &value));
    note(value);
    U other = 0xbeef;
    note(RtlCharToInteger(s, base, &other));
    note(other);
}
static void print(U x, U base, U cap) {
    W out[36];
    for (U i = 0; i < 36; i++)
        out[i] = 0x55aa;
    String d = {2, cap, out};
    note(RtlIntegerToUnicodeString(x, base, &d));
    note(size(d));
    U stamp = 0;
    for (U i = 0; i < 36; i++)
        stamp = stamp * 37 + out[i];
    note(stamp);
    note(out[0]);
    note(out[d.len / 2]);
}
void start(void) {
    SetLastError(0x6abc);
    parse("  -42 ", 0);
    parse("+0xff", 0);
    parse("0X2a", 0);
    parse("-0b101", 0);
    parse("0o52", 0);
    parse("052", 0);
    parse("0xff", 16);
    parse("FaD", 16);
    parse("4294967297", 10);
    parse("10101x1", 2);
    parse("!!!", 10);
    parse("42", 3);
    parse("", 0);
    print(42, 0, 8);
    print(42, 8, 8);
    print(0, 10, 2);
    print(0xdecaf, 16, 16);
    print(0xffffffff, 2, 66);
    print(1234, 10, 8);
    print(1234, 10, 6);
    print(1234, 3, 16);
    note(GetLastError());
    finish();
}
