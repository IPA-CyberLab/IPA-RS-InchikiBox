// InchikiBox only. Exercise bounded allocation and ordinal imports of
// four Automation APIs. All strings, tags and addresses are our fixtures.
#include "../msipkg/output.h"
typedef struct {
    W tag, pad[3];
    W *s;
    Q tail;
} Value;
API W *SysAllocString(const W *);
API W *SysAllocStringLen(const W *, D);
API int SysReAllocStringLen(W **, const W *, D);
API void SysFreeString(W *);
API D SysStringLen(W *);
API void VariantInit(Value *);
API D VariantCopy(Value *, const Value *);
API D VariantClear(Value *);
static int option(const W *suffix, D n) {
    const W *p = GetCommandLineW();
    D length = 0;
    while (p[length])
        length++;
    return length >= n && same(p + length - n, suffix);
}
void start(void) {
    W *s = SysAllocString(L"日本語");
    CHECK(s && SysStringLen(s) == 3, 10);
    if (option(L" length", 7)) {
        ((volatile B *)s)[-1] = 16;
        SysStringLen(s);
        ExitProcess(11);
    }
    if (option(L" mismatch", 9)) {
        SysFreeString(s + 1);
        ExitProcess(12);
    }
    CHECK(!SysAllocStringLen(0, ~0ul), 13);
    W *old = s;
    CHECK(!SysReAllocStringLen(&s, 0, ~0ul), 14);
    CHECK(old == s && s[2] == L'語' && SysStringLen(s) == 3, 15);
    Value dst, src;
    VariantInit(&dst);
    VariantInit(&src);
    dst.tag = 8;
    dst.s = s;
    src.tag = 0x2008;
    CHECK(VariantCopy(&dst, &src) == 0x80004001 && dst.s == s, 16);
    CHECK(VariantClear(&src) == 0x80004001 && src.tag == 0x2008, 17);
    src.tag = 15;
    CHECK(VariantClear(&src) == 0x80020008 && src.tag == 15, 18);
    CHECK(VariantCopy(&dst, &src) == 0x80020008 && dst.tag == 8 && dst.s == s, 19);
    CHECK(!VariantClear(&dst) && !dst.tag, 20);
    for (D i = 0; i < 540; i++) {
        s = SysAllocString(L"abc");
        CHECK(s && SysStringLen(s) == 3 && s[1] == 'b', 21);
        SysFreeString(s);
    }
    append("bstr bounds, ownership and ordinals");
    finish(0);
}
