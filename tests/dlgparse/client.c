#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    item(p, 10);
    const W *values[] = {L"",
                         L" ",
                         L"+",
                         L"-",
                         L"-0",
                         L" +12",
                         L" -42",
                         L"0x15",
                         L"1234文字",
                         L"１２３",
                         L"\t42",
                         L"000022",
                         L"2147483647",
                         L"2147483648",
                         L"4294967295",
                         L"4294967296",
                         L"-1",
                         L"-2147483648",
                         L"-2147483649",
                         L"000000000000000000001",
                         L"99999999999999999999",
                         L"10 20",
                         L"--2"};
    for (U i = 0; i < COUNT(values); i++) {
        CHECK(SetDlgItemTextW(p, 10, values[i]), 7);
        for (int sign = 0; sign <= 1; sign++) {
            int ok = 7;
            note(GetDlgItemInt(p, 10, &ok, sign));
            note(ok);
        }
    }
    finish_tree(p);
}
