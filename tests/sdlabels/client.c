// Select audit and mandatory label entries independently. Measure the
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
    const W *mix = L"S:AI(AU;SAFA;FR;;;WD)(ML;;NW;;;ME)";
    one(mix, 8);
    one(mix, 16);
    one(mix, 24);
    one(L"S:(AU;SA;GW;;;SY)", 16);
    one(L"S:(ML;;NW;;;ME)", 16);
    one(L"D:PAI(A;CI;FA;;;SY)(A;ID;0x123abc;;;WD)", 4);
    one(L"D:(A;;RC;;;S-1-5-111-222-333)", 4);
    one(L"D:(A;;GRGW;;;WD)(A;;GA;;;WD)(A;;GX;;;WD)", 4);
    one(L"D:NO_ACCESS_CONTROL", 4);
    one(L"O:SY", 4);
    finish(0);
}
