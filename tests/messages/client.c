// All resource data, inserts and format strings are part of this PE.
#include "../msipkg/output.h"
API D FormatMessageW(D, const void *, D, D, void *, D, const void *);
API D FormatMessageA(D, const void *, D, D, void *, D, const void *);
API D GetLastError(void);
API void SetLastError(D);
API Q GetModuleHandleW(const W *);
API Q LocalSize(Q);
API Q LocalFree(Q);
static W outw[280];
static char outa[280];
static void field(const char *name, D value) {
    append(name);
    number(value);
}
static int equal(const char *s, const char *p) {
    while (*s && *s == *p) {
        s++;
        p++;
    }
    return *s == *p;
}
__declspec(noinline) static D arguments(const W *pattern, ...) {
    __builtin_va_list args;
    __builtin_va_start(args, pattern);
    D n = FormatMessageW(0x400, pattern, 0, 0, outw, 280, &args);
    __builtin_va_end(args);
    return n;
}
void start(void) {
    const W *word = L"保存";
    Q argv[4] = {(Q)word, 0x6f, 0u - 327, 7};
    SetLastError(55);
    D n = FormatMessageW(0x2400, L"%2!04X! %1 %3!d! %% %4!u!%n%0omit", 0, 0, outw, 280, argv);
    field("insert=", n);
    field(",", same(outw, L"006F 保存 -327 % 7\r\n"));
    Q instance = GetModuleHandleW(0);
    CHECK(instance, 11);
    n = FormatMessageW(0x2800, (void *)instance, 0x1201, 0x411, outw, 280, argv);
    field(" module=", n);
    field(",", same(outw, L"処理 保存 006F\r\n"));
    W *copy = 0;
    n = FormatMessageW(0x2500, L"[%2!u!] %1", 0, 0, &copy, 80, argv);
    field(" alloc=", n);
    field(",", n && copy && same(copy, L"[111] 保存"));
    if (copy) {
        field(",", LocalSize((Q)copy) >= 160);
        CHECK(!LocalFree((Q)copy), 12);
    } else
        field(",", 0);
    n = arguments(L"%1 %2!I64u!", word, 5000000000ull);
    field(" va=", n);
    field(",", same(outw, L"保存 5000000000"));
    n = FormatMessageW(0x600, L"Code %1!08X!", 0, 0, outw, 280, 0);
    field(" ignore=", n);
    field(",", same(outw, L"Code %1!08X!"));
    Q parts[2] = {(Q) "text", 17};
    n = FormatMessageA(0x2400, "[%1,%2!d!]", 0, 0, outa, 280, parts);
    field(" ansi=", n);
    field(",", equal(outa, "[text,17]"));
    SetLastError(15);
    n = FormatMessageW(0x400, L"Long", 0, 0, outw, 4, 0);
    D small = GetLastError();
    field(" short=", n);
    field(",", small);
    n = FormatMessageW(0x800, (void *)instance, 0x1203, 0x411, outw, 280, 0);
    D missing = GetLastError();
    field(" absent=", n);
    field(",", missing);
    if (private_profile()) {
        Q first[1] = {19};
        CHECK(FormatMessageW(0x2800, (void *)instance, 0x1202, 0x411, outw, 280, first) &&
                  same(outw, L"日本 19"),
              21);
        CHECK(FormatMessageA(0x2800, (void *)instance, 0x1202, 0x411, outa, 280, first) == 7 &&
                  equal(outa, "\x93\xfa\x96\x7b 19"),
              22);
        CHECK(FormatMessageW(0x1200, 0, 0x80070005u, 0x411, outw, 280, 0) &&
                  same(outw, L"アクセスが許可されていません。\r\n"),
              23);
        CHECK(FormatMessageW(0x12ff, 0, 1060, 0x411, outw, 280, 0) &&
                  same(outw, L"対象のサービスは未登録です。 "),
              24);
        CHECK(!FormatMessageW(0x1200, 0, 0x7ffe, 0, outw, 280, 0) && GetLastError() == 317, 25);
        CHECK(!FormatMessageW(0x2400, L"%1!I64u!", 0, 0, outw, 280, argv) && GetLastError() == 50,
              26);
        CHECK(!FormatMessageW(0x2400, L"%1!u", 0, 0, outw, 280, argv) && GetLastError() == 87, 27);
        CHECK(!FormatMessageW(0x400, L"%1", 0, 0, outw, 280, 0) && GetLastError() == 87, 28);
    }
    finish(0);
}
