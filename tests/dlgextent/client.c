#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    item(p, 10);
    const W *values[] = {
        L"21474836470",      L"2147483649",  L"2147483650",
        L"3000000000",       L"4294967294",  L"-2147483647",
        L"-2147483648",      L"-2147483649", L"-4294967295",
        L"4294967296",       L"4294967297",  L"5000000000",
        L"9999999999",       L"10000000000", L"000000000000000000000000000000000000000000000012345",
        L"1234567890123456", L"4294967295x", L"-0x",
        L"--2147483648",     L"2147483648x", L"000002147483648",
        L"21474836480",      L"9876543210"};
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
