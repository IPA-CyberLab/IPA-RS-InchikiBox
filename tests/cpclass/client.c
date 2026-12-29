// Isolate punctuation, controls and half-width Japanese flags.
#include "../msipkg/output.h"
API int GetStringTypeW(D, const W *, int, W *);
API int GetStringTypeExW(D, D, const W *, int, W *);
static W sample[256], first[257], second[257];
static void section(D start, D n) {
    D end = start + n, weighted = 0;
    for (D i = start; i < end; ++i)
        weighted += first[i] * (i + 1);
    append("/");
    number(weighted);
}
void start(void) {
    for (D i = 0; i < 256; ++i) {
        sample[i] = i < 160 ? i : i < 223 ? i - 160 + 0xff61 : 0;
    }
    for (D type = 1; type <= 4; type *= 2) {
        first[256] = second[256] = 0xcabc;
        CHECK(GetStringTypeW(type, sample, 256, first), 10 + type);
        CHECK(GetStringTypeExW(0x411, type, sample, 256, second), 20 + type);
        CHECK(first[256] == 0xcabc && second[256] == 0xcabc, 30 + type);
        for (D i = 0; i < 256; ++i)
            CHECK(first[i] == second[i], 40 + type);
        if (type != 1)
            append(" ");
        append("next=");
        number(first[0x85]);
        section(0, 32);
        section(32, 95);
        section(127, 33);
        section(160, 63);
    }
    // Every ASCII punctuation mark and selected Japanese characters.
    append(" signs=");
    for (D i = 32; i < 127; ++i) {
        if ((i >= '0' && i <= '9') || (i >= 'A' && i <= 'Z') || (i >= 'a' && i <= 'z'))
            continue;
        number(first[i]);
        append(",");
    }
    static const W extra[] = {9, 10, 11, 12, 13, 28, 29, 30, 31, 127, 160, 161, 162,
                              163, 164, 165, 166, 167, 173, 174, 175, 176, 177,
                              193, 205, 219, 220, 221, 222};
    for (D i = 0; i < sizeof extra / sizeof extra[0]; ++i) {
        if (i)
            append(",");
        number(first[extra[i]]);
    }
    finish(0);
}
