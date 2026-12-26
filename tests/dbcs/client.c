#include "../pageinfo/probe.h"
static void leads(U page) {
    reset();
    for (U i = 0; i < 256; i += 32) {
        U bits = 0;
        for (U k = 0; k < 32; k++)
            bits |= (U) !!IsDBCSLeadByteEx(page, i + k) << k;
        note(bits);
    }
    note(GetLastError());
}
void start(void) {
    const U pages[] = {0, 1, 2, 3, 932, 65001, 0xfffe, 99999};
    for (U i = 0; i < COUNT(pages); i++) {
        reset();
        note(IsValidCodePage(pages[i]));
        note(GetLastError());
    }
    leads(932);
    leads(65001);
    leads(0xfffe);
    if (GetACP() == 932)
        for (U i = 0; i < 256; i++) {
            int expected = IsDBCSLeadByteEx(932, i);
            CHECK(expected == IsDBCSLeadByte(i) && expected == IsDBCSLeadByteEx(0, i) &&
                      expected == IsDBCSLeadByteEx(1, i) && expected == IsDBCSLeadByteEx(3, i),
                  2);
        }
    done();
}
