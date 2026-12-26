#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    item(p, 10);
    const W *values[] = {L"10 ",  L" 10 ",   L"  10",   L"1 2", L"1  2", L"   ",   L"-",   L"-  ",
                         L"--",   L" -  1 ", L"0 0",    L"1\t", L"\t1",  L"\r\n1", L"\n2", L" +3",
                         L"  -0", L"---",    L"  -- 2", L"+-3", L"00a",  L" 002a", L"   0"};
    for (unsigned i = 0; i < COUNT(values); i++) {
        CHECK(SetDlgItemTextW(p, 10, values[i]), 7);
        for (int sign = 0; sign < 2; sign++) {
            int ok = 7;
            note(GetDlgItemInt(p, 10, &ok, sign));
            note(ok);
        }
    }
    finish_tree(p);
}
