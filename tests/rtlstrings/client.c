#include "api.h"
static W buf[12];
static B raw[12];
static String d;
static void clear(U bytes) {
    d = (String){2, bytes, buf};
    for (U i = 0; i < 12; i++)
        buf[i] = 0xface;
}
static void dump(void) {
    note(size(d));
    for (U i = 0; i < 5; i++)
        note(buf[i]);
}
void start(void) {
    String a, b;
    SetLastError(0x6abc);
    RtlInitUnicodeString(&a, 0);
    note(size(a));
    note(!a.data);
    RtlInitUnicodeString(&a, L"");
    note(size(a));
    note(!!a.data);
    static const W word[] = L"東Ab京";
    RtlInitUnicodeString(&a, word);
    note(size(a));
    note(a.data == word);
    clear(10);
    RtlCopyUnicodeString(&d, &a);
    dump();
    clear(6);
    RtlCopyUnicodeString(&d, &a);
    dump();
    clear(8);
    RtlCopyUnicodeString(&d, 0);
    dump();
    clear(8);
    buf[0] = '!';
    note(RtlAppendUnicodeStringToString(&d, &a));
    dump();
    clear(8);
    buf[0] = '1';
    note(RtlAppendUnicodeToString(&d, L"二三"));
    dump();
    note(RtlAppendUnicodeToString(&d, L"四"));
    dump();
    note(RtlAppendUnicodeToString(&d, 0));
    note(size(d));
    RtlInitUnicodeString(&b, L"東aB京");
    note(RtlCompareUnicodeString(&a, &b, 0));
    note(RtlCompareUnicodeString(&a, &b, 1));
    note(RtlEqualUnicodeString(&a, &b, 0));
    note(RtlEqualUnicodeString(&a, &b, 1));
    b.len = 4;
    note(RtlCompareUnicodeString(&a, &b, 1));
    note(RtlCompareUnicodeString(&b, &a, 1));
    note(RtlPrefixUnicodeString(&b, &a, 0));
    note(RtlPrefixUnicodeString(&b, &a, 1));
    note(RtlPrefixUnicodeString(&a, &b, 1));
    RtlInitUnicodeString(&b, L"東Ab空");
    note(RtlCompareUnicodeString(&a, &b, 0));
    RtlInitUnicodeString(&b, L"東Ab京");
    note(RtlEqualUnicodeString(&a, &b, 0));
    RtlInitString(&a, "Abcd");
    note(size(a));
    RtlInitAnsiString(&b, "abCD");
    note(size(b));
    note(RtlCompareString(&a, &b, 0));
    note(RtlEqualString(&a, &b, 0));
    note(RtlEqualString(&a, &b, 1));
    b.len = 3;
    note(RtlCompareString(&a, &b, 1));
    for (U i = 0; i < 12; i++)
        raw[i] = 0x77;
    d = (String){0, 6, raw};
    RtlCopyString(&d, &a);
    note(size(d));
    note(raw[0]);
    note(raw[3]);
    note(raw[4]);
    note(raw[5]);
    RtlCopyString(&d, 0);
    note(size(d));
    note(raw[0]);
    RtlInitString(&a, 0);
    note(size(a));
    note(!a.data);
    note(RtlUpperChar('g'));
    static const W letters[] = L"AzｊＢあカ日";
    for (U i = 0; letters[i]; i++) {
        note(RtlUpcaseUnicodeChar(letters[i]));
        note(RtlDowncaseUnicodeChar(letters[i]));
    }
    note(GetLastError());
    finish();
}
