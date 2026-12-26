#include "../localeid/api.h"
static void find(U flags, const W *a, int na, const W *b, int nb, int fold) {
    reset();
    record(FindStringOrdinal(flags, a, na, b, nb, fold), 0);
}
void start(void) {
    const W *s = L"aＢc日本Ａbc日本AｂC";
    U flags[] = {0, 0x400000, 0x800000, 0x100000, 0x200000};
    for (U i = 0; i < COUNT(flags); i++) {
        U mode = flags[i];
        find(mode, s, -1, L"日本", -1, 0);
        find(mode, s, -1, L"日本", 1, 1);
        find(mode, s, -1, L"AｂC", -1, 0);
        find(mode, s, -1, L"AｂC", -1, 1);
        find(mode, s, -1, L"abc", -1, 1);
        find(mode, s, -1, L"", 0, 0);
        find(mode, L"", 0, L"", 0, 0);
    }
    find(0x400000, L"A\0ba", 4, L"ba", 2, 0);
    find(0x800000, L"A\0ba", 4, L"a", 1, 1);
    find(0x400000, s, -1, L"ABCDEFGHIJKLMN", -1, 1);
    find(0xc00000, s, -1, L"日本", -1, 0);
    find(1, s, -1, L"日本", -1, 0);
    find(0x400000, s, -2, L"日本", -1, 0);
    find(0x400000, 0, 0, L"日本", -1, 0);
    find(0x400000, s, -1, 0, 0, 0);
    find(0x400000, s, -1, L"日本", -1, 2);
    done();
}
