#include "../localeid/api.h"
static void map(U flags, const W *s) {
    reset();
    record(LCMapStringW(Japanese, flags, s, -1, data.w, 40), 5);
}
void start(void) {
    map(Hira, L"カタカナガパヴ");
    map(Hira, L"ッャョヵヶヽヾ");
    map(Hira, L"ｱｶﾞﾊﾟｳﾞ");
    map(Hira, L"ヷヸヹヺ");
    map(Kata, L"ひらがなあいう");
    map(Kata, L"ぁっょゎゕゖゔゐゑ");
    map(Kata, L"ゝゞー日本漢字");
    map(Kata, L"ｶﾞぱｱＡ");
    map(Hira | Full, L"ｱｶﾞﾊﾟｳﾞ");
    map(Kata | Full, L"ｶﾞぱｱＡ");
    map(Hira | Half, L"がガＡｱ");
    map(Kata | Half, L"がガＡｱ");
    map(Full | Kata | Upper, L"ｶﾞぱaＡ");
    done();
}
