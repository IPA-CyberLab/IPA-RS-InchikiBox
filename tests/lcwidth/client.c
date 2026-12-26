#include "../localeid/api.h"
static void map(U flags, const W *s) {
    reset();
    record(LCMapStringEx(L"ja-JP", flags, s, -1, data.w, 40, 0, 0, 0), 5);
}
void start(void) {
    map(Full, L"a1 Z!~");
    map(Full, L"\\\"'$`");
    map(Full, L"¥¢£¬¯");
    map(Full, L"｡｢｣､･ｰ");
    map(Full, L"ｳﾞﾊﾟｶﾞｸ");
    map(Full, L"ﾊﾞﾊﾟｳﾞﾜﾞｦﾞ");
    map(Half, L"Ａｂ１　～！");
    map(Half, L"＼＂＇＄｀");
    map(Half, L"￥￠￡￢￣");
    map(Half, L"。「」、・ー");
    map(Half, L"ヴパガハ");
    map(Half, L"がぱゔあ");
    map(Half, L"ヷヺヵヶヮ");
    done();
}
