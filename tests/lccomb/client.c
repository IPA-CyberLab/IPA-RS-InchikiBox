#include "../localeid/api.h"
static void map(U flags, const W *s) {
    reset();
    record(LCMapStringEx(L"ja-JP", flags, s, -1, data.w, 85, 0, 0, 0), 5);
}
void start(void) {
    map(Full, L"ﾞﾟ゛゜\u3099\u309a");
    map(Half, L"ﾞﾟ゛゜\u3099\u309a");
    map(Full, L"わﾞゐﾞゑﾞをﾞ");
    map(Full, L"ワﾞヰﾞヱﾞヲﾞ");
    map(Full, L"ゝ゛ヽﾞンﾞﾝﾞ");
    map(Full, L"a\u0301e\u0301");
    map(Full, L"＼\\¥￥");
    map(Half, L"＼\\¥￥");
    map(Full, L"ｱﾞﾊﾞｧﾞｩﾞ");
    map(Half, L"ヰヱヷヸヹヺ");
    map(Half, L"ヿヱヵヶヮー");
    map(Hira | Full, L"ﾜﾞｦﾞｳﾞ");
    map(Kata | Full, L"わﾞをﾞうﾞ");
    done();
}
