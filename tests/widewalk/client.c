#include "../pageinfo/probe.h"
void start(void) {
    static const W probes[] = {0x300,  0x301,  0x308,  0x345,  0x34f,  0x361,  0x36f,  0x370,
                               0x483,  0x5b0,  0x3099, 0x309a, 0x309b, 0x309c, 0xff9e, 0xff9f,
                               0x200b, 0x200d, 0x202e, 0x2060, 0xd7ff, 0xd800, 0xd801, 0xd83c,
                               0xd83d, 0xdbff, 0xdc00, 0xdf63, 0xdfff, 0xe000, 0xfe00, 0xfe0f,
                               0xfe10, 0xfe20, 0xfeff, 0x3005, 0x20dd, 0x20e3, 0x1ab0, 0x1dc0};
    reset();
    for (U i = 0; i < COUNT(probes); ++i) {
        W pair[4] = {'A', probes[i], 'Z', 0};
        note((U)(CharNextW(pair) - pair));
        note((U)(CharPrevW(pair, pair + 2) - pair));
    }
    note(GetLastError());
    static const W word[] = {0xd83c, 0xdf63, 0xd83d, 0xde00, 'X', 0};
    for (U i = 0; i < COUNT(word); ++i) {
        note((U)(CharNextW(word + i) - word));
        note((U)(CharPrevW(word, word + i) - word));
    }
    done();
}
