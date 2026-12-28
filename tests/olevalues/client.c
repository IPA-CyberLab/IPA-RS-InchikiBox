// Only documented names are called. Ordinal results are compared to
// those addresses in this process and never called or printed as pointers.
#include "../msipkg/output.h"
typedef struct {
    W tag, pad[3];
    union {
        W *s;
        W **ref;
        Q n;
    };
    Q tail;
} Value;
_Static_assert(sizeof(Value) == 24, "Win64 variant");
API W *SysAllocString(const W *);
API W *SysAllocStringLen(const W *, D);
API W *SysAllocStringByteLen(const char *, D);
API int SysReAllocStringLen(W **, const W *, D);
API void SysFreeString(W *);
API D SysStringLen(W *);
API D SysStringByteLen(W *);
API void VariantInit(Value *);
API D VariantCopy(Value *, const Value *);
API D VariantClear(Value *);
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
static const char *const names[] = {
#include "entries.inc"
};
#define LENGTH (sizeof(names) / sizeof(*names))
static Q addresses[LENGTH];
static D ids[LENGTH];
static D prefix(const W *s) {
    const B *p = (const B *)s;
    return p[-4] | ((D)p[-3] << 8) | ((D)p[-2] << 16) | ((D)p[-1] << 24);
}
static void check_text(W *s) {
    CHECK(s && SysStringLen(s) == 4 && SysStringByteLen(s) == 8 && prefix(s) == 8, 16);
    CHECK(s[0] == L'日' && !s[1] && s[2] == L'本' && s[3] == L'A' && !s[4], 17);
}
static void check_values(void) {
    CHECK(!SysAllocString(0) && !SysStringLen(0) && !SysStringByteLen(0), 10);
    SysFreeString(0);
    W *s = SysAllocString(L"");
    CHECK(s && !s[0] && !prefix(s) && !SysStringLen(s), 11);
    SysFreeString(s);
    W *odd = SysAllocStringByteLen("A\0B", 3);
    CHECK(odd && SysStringByteLen(odd) == 3 && SysStringLen(odd) == 1, 12);
    const B *b = (const B *)odd;
    CHECK(prefix(odd) == 3 && b[0] == 'A' && !b[1] && b[2] == 'B' && !b[3] && !b[4], 13);
    SysFreeString(odd);
    static const W raw[] = {L'日', 0, L'本', L'A'};
    s = SysAllocStringLen(raw, 4);
    check_text(s);
    Value from, to;
    from.tag = 123;
    VariantInit(&from);
    CHECK(!from.tag, 18);
    from.tag = 8;
    from.s = s;
    VariantInit(&to);
    to.s = SysAllocString(L"old");
    CHECK(to.s, 19);
    to.tag = 8;
    CHECK(!VariantCopy(&to, &from) && to.tag == 8 && to.s != from.s, 20);
    check_text(to.s);
    CHECK(!VariantCopy(&to, &to), 21);
    check_text(to.s);
    CHECK(!VariantClear(&from) && !from.tag, 22);
    check_text(to.s);
    CHECK(!VariantClear(&to) && !to.tag, 23);
    s = 0;
    CHECK(SysReAllocStringLen(&s, raw, 4), 24);
    check_text(s);
    CHECK(SysReAllocStringLen(&s, L"xyz", 2), 25);
    CHECK(SysStringLen(s) == 2 && *s == 'x' && s[1] == 'y' && !s[2], 26);
    from.tag = 0x4008;
    from.ref = &s;
    CHECK(!VariantCopy(&to, &from) && to.tag == 0x4008 && to.ref == &s, 27);
    CHECK(!VariantClear(&from) && !VariantClear(&to) && SysStringLen(s) == 2, 28);
    SysFreeString(s);
    from.tag = 21;
    from.n = 0xa112223344556677ull;
    CHECK(!VariantCopy(&to, &from) && to.tag == 21 && to.n == from.n, 29);
    CHECK(!VariantClear(&from) && !VariantClear(&to) && !VariantClear(&to), 30);
}
void start(void) {
    check_values();
    Q dll = GetModuleHandleW(L"oleaut32.dll");
    CHECK(dll, 31);
    for (D i = 0; i < LENGTH; i++) {
        addresses[i] = GetProcAddress(dll, names[i]);
        CHECK(addresses[i], 32);
    }
    for (D id = 1; id <= 256; id++) {
        Q current = GetProcAddress(dll, (const char *)(Q)id);
        if (current)
            for (D i = 0; i < LENGTH; i++)
                if (current == addresses[i])
                    ids[i] = ids[i] ? 65535 : id;
    }
    append("bstr=4,8,3 variant=8,16392,21 ids=");
    for (D i = 0; i < LENGTH; i++) {
        if (i)
            append(",");
        number(ids[i]);
    }
    finish(0);
}
