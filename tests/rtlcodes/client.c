#include "../rtlstrings/api.h"
static String src, d;
static W buffer[16];
static void reset(U len) {
    for (U i = 0; i < 16; i++)
        buffer[i] = 0x5a5a;
    d = (String){0, len, buffer};
}
static void dump(void) {
    note(size(d));
    note(d.data == buffer);
    U stamp = 0;
    for (U i = 0; i < 16; i++)
        stamp = stamp * 37 + buffer[i];
    note(stamp);
    note(buffer[0]);
    note(buffer[1]);
    note(buffer[3]);
}
static void release(U unicode) {
    note(size(d));
    note(!!d.data);
    U stamp = 0;
    for (U i = 0; i < d.len; i++)
        stamp = stamp * 37 + ((B *)d.data)[i];
    note(stamp);
    if (unicode)
        RtlFreeUnicodeString(&d);
    else
        RtlFreeAnsiString(&d);
    note(size(d));
    note(!d.data);
}
void start(void) {
    SetLastError(0x6abc);
    static char text[] = "Ab\0z";
    src = (String){4, 5, text};
    reset(12);
    note(RtlAnsiStringToUnicodeString(&d, &src, 0));
    dump();
    reset(8);
    note(RtlAnsiStringToUnicodeString(&d, &src, 0));
    dump();
    reset(2);
    note(RtlAnsiStringToUnicodeString(&d, &src, 0));
    dump();
    d = (String){0};
    note(RtlAnsiStringToUnicodeString(&d, &src, 1));
    release(1);
    RtlInitUnicodeString(&src, L"Abcd");
    reset(8);
    note(RtlUnicodeStringToAnsiString(&d, &src, 0));
    dump();
    reset(4);
    note(RtlUnicodeStringToAnsiString(&d, &src, 0));
    dump();
    reset(1);
    note(RtlUnicodeStringToAnsiString(&d, &src, 0));
    dump();
    d = (String){0};
    note(RtlUnicodeStringToAnsiString(&d, &src, 1));
    release(0);
    RtlInitUnicodeString(&src, L"Abｊカ");
    reset(10);
    note(RtlUpcaseUnicodeString(&d, &src, 0));
    dump();
    reset(8);
    note(RtlDowncaseUnicodeString(&d, &src, 0));
    dump();
    reset(6);
    note(RtlUpcaseUnicodeString(&d, &src, 0));
    dump();
    d = (String){0};
    note(RtlUpcaseUnicodeString(&d, &src, 1));
    release(1);
    d = (String){0};
    note(RtlDowncaseUnicodeString(&d, &src, 1));
    release(1);
    note(GetLastError());
    finish();
}
