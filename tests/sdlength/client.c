// Compare returned WCHAR counts with the first terminator; never read
// beyond the string even when the count is greater than its visible length.
#include "../msipkg/output.h"
API int ConvertStringSecurityDescriptorToSecurityDescriptorW(const W *, D, void **, D *);
API int ConvertSecurityDescriptorToStringSecurityDescriptorW(const void *, D, D, W **, D *);
API Q LocalFree(Q);
static void measure(const W *input, D parts) {
    void *sd = 0;
    W *out = 0;
    D cap = 0, n = 0;
    CHECK(ConvertStringSecurityDescriptorToSecurityDescriptorW(input, 1, &sd, 0), 1);
    CHECK(ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, 1, parts, &out, &cap) && out, 2);
    while (n < cap && out[n])
        ++n;
    CHECK(n < cap && n < 192, 3);
    if (pos)
        append("/");
    number(n);
    append(",");
    number(cap);
    CHECK(!LocalFree((Q)out) && !LocalFree((Q)sd), 4);
}
void start(void) {
    measure(L"O:SY", 1);
    measure(L"G:BA", 2);
    measure(L"O:SYG:BA", 3);
    measure(L"D:", 4);
    measure(L"D:P", 4);
    measure(L"D:(A;;GR;;;WD)", 4);
    measure(L"D:P(D;;GW;;;BG)(A;OICI;GR;;;WD)", 4);
    measure(L"O:SYG:BAD:P(D;;GW;;;BG)(A;OICI;GR;;;WD)", 7);
    measure(L"O:S-1-5-111-222-333", 1);
    measure(L"S:(ML;;NW;;;ME)", 8);
    finish(0);
}
