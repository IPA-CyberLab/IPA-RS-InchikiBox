// Select file permissions independently. Measure the
// returned count without reading a character beyond the first NUL.
#include "../msipkg/output.h"
API int ConvertStringSecurityDescriptorToSecurityDescriptorW(const W *, D, void **, D *);
API int ConvertSecurityDescriptorToStringSecurityDescriptorW(const void *, D, D, W **, D *);
API D GetLastError(void);
API Q LocalFree(Q);
static void one(const W *input, D which) {
    void *sd = 0;
    W *out = 0;
    D cap = 0, n = 0, mask = 0;
    if (pos)
        append("/");
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(input, 1, &sd, 0)) {
        append("p");
        number(GetLastError());
        return;
    }
    if (!ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, 1, which, &out, &cap)) {
        append("f");
        number(GetLastError());
    } else {
        CHECK(out, 1);
        while (n < 192 && out[n]) {
            if (n && out[n - 1] == '(') {
                if (out[n] == 'M')
                    mask |= 1;
                if (out[n] == 'A')
                    mask |= 2;
            }
            n++;
        }
        CHECK(n < 192, 2);
        number(n);
        append(",");
        number(cap);
        append(",");
        number(mask);
        CHECK(!LocalFree((Q)out), 3);
    }
    CHECK(!LocalFree((Q)sd), 4);
}
void start(void) {
    one(L"D:(A;;0x200;;;WD)", 4);
    one(L"D:(A;;0x2000;;;WD)", 4);
    one(L"D:(A;;0x10200;;;WD)", 4);
    one(L"D:(A;;0x200000;;;WD)", 4);
    one(L"D:(A;;0x2000000;;;WD)", 4);
    one(L"D:(A;;0x9000f200;;;WD)", 4);
    one(L"D:(A;;0x200;;;WD)(A;;0x1000;;;SY)", 4);
    one(L"D:PNO_ACCESS_CONTROL", 4);
    one(L"D:(A;;GA;;;WD)", 4);
    one(L"D:(A;;CCDC;;;WD)", 4);
    finish(0);
}
