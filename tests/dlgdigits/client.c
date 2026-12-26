#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    item(p, 10);
    const W *values[] = {L"１2３",   L"１２３４５６７８９０",
                         L"１２３",  L"－４５",
                         L"-４５",   L"＋２",
                         L"　１６",  L"２　",
                         L"٣٢١",     L"۴۵",
                         L"12.5",    L"2-",
                         L"1-2",     L"-1-",
                         L"---2",    L"- 5",
                         L"+1",      L"1,000",
                         L"1２漢字", L"〇",
                         L"１万",    L"010",
                         L"0xF"};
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
