#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/rows.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
enum { Size = 2 * MaxHeight * MaxWidth * 3 };
static u8 shown[Size], drawn[Size], result[Size], expected[Size];
static u8 packet[RowLimit + 1];
static void check(void) {
    for (unsigned i = 0; i < Size; i++)
        CHECK(shown[i] == expected[i] && result[i] == expected[i]);
    CHECK(packet[RowLimit] == 0xa5);
}
static unsigned commit(unsigned owner, unsigned seq) {
    unsigned n = pack_rows(packet, owner, seq, shown, drawn);
    CHECK(n <= RowLimit && n == row_length(packet, seq, 0));
    CHECK(!apply_rows(result, packet, n, seq - 1, 0));
    CHECK(!apply_rows(result, packet, n - 1, seq, 0));
    CHECK(apply_rows(result, packet, n, seq, 0));
    for (unsigned row = 0; row < MaxHeight; row++) {
        unsigned start = (2 * row + owner) * MaxWidth * 3;
        for (unsigned i = start; i < start + MaxWidth * 3; i++)
            expected[i] = drawn[i];
    }
    check();
    return n;
}
static void full_screen(void) {
    static u8 data[ScreenLimit + 1];
    data[ScreenLimit] = 0x95;
    memset(shown, 0, Size);
    memset(result, 0, Size);
    memset(drawn, 0xbb, Size);
    unsigned n = RowHeader;
    for (unsigned i = 0; i < MaxHeight; i++) {
        unsigned offset = i * RowWidth * 2;
        n += append_row(data + n, i, RowBlocks * 2, shown + offset, drawn + offset);
    }
    CHECK(finish_rows(data, n, 7, ScreenRows) == ScreenLimit);
    CHECK(data[n] == 0x95 && !row_length(data, 7, 0) && row_length(data, 7, 1) == n);
    CHECK(!apply_rows(result, data, n, 7, 0) && !apply_rows(result, data, n - 16, 7, 1));
    unsigned last = n - 2 * RowWidth - 4;
    data[last + 3] = 2 * RowBlocks + 1;
    CHECK(!apply_rows(result, data, n, 7, 1));
    data[last + 3] = 2 * RowBlocks;
    CHECK(!result[0] && !result[Size - 1] && apply_rows(result, data, n, 7, 1));
    for (unsigned i = 0; i < Size; i++)
        CHECK(result[i] == drawn[i] && shown[i] == drawn[i]);
    CHECK(!append_row(data + 16, 0, RowBlocks * 2, shown, drawn));
    drawn[RowWidth - 1] = 3;
    drawn[RowWidth] = 4;
    n = 16 + append_row(data + 16, 0, RowBlocks * 2, shown, drawn);
    CHECK(n == 52 && data[18] == RowBlocks - 1 && data[19] == RowBlocks + 1);
    finish_rows(data, n, 8, 0);
    CHECK(!apply_rows(result, data, n, 8, 1));
    finish_rows(data, n, 8, ScreenRows);
    CHECK(!apply_rows(result, data, n, 8, 0));
    CHECK(apply_rows(result, data, n, 8, 1));
    CHECK(result[RowWidth - 1] == 3 && result[RowWidth] == 4);
    encode(data + 4, 4, ScreenLimit + 1);
    CHECK(!row_length(data, 8, 1));
}
void boot(void) {
    packet[RowLimit] = 0xa5;
    CHECK(commit(1, 1) == 16);
    drawn[0] = 1;
    drawn[Size - 1] = 254;
    CHECK(commit(0, 2) == 36 && result[Size - 1] == 0);
    CHECK(commit(1, 3) == 36);
    memset(drawn, 0x55, Size);
    CHECK(commit(0, 4) == RowLimit);
    CHECK(commit(1, 5) == RowLimit);
    // Two short, separated rows. Every truncation and a corrupted second
    // descriptor must leave even the first valid row untouched.
    drawn[0] = 0;
    drawn[RowWidth * 2 + 16] = 0;
    unsigned n = pack_rows(packet, 0, 6, shown, drawn);
    CHECK(n == 56);
    for (unsigned i = 0; i < n; i++) {
        encode(packet + 4, 4, i);
        if (i != 16 && i != 36)
            CHECK(!apply_rows(result, packet, i, 6, 0));
    }
    encode(packet + 4, 4, n);
    for (unsigned i = 0; i < 16; i++) {
        packet[i] ^= 0xff;
        CHECK(!apply_rows(result, packet, n, 6, 0));
        packet[i] ^= 0xff;
    }
    encode(packet + 36, 2, 0);
    CHECK(!apply_rows(result, packet, n, 6, 0));
    encode(packet + 36, 2, MaxHeight);
    CHECK(!apply_rows(result, packet, n, 6, 0));
    encode(packet + 36, 2, 1);
    packet[39] = 1;
    CHECK(!apply_rows(result, packet, n, 6, 0));
    packet[39] = RowBlocks + 1;
    CHECK(!apply_rows(result, packet, n, 6, 0));
    CHECK(result[0] == 0x55 && result[RowWidth * 2 + 16] == 0x55);
    packet[39] = 2;
    CHECK(apply_rows(result, packet, n, 6, 0));
    expected[0] = expected[RowWidth * 2 + 16] = 0;
    check();
    u32 r = 41;
    for (unsigned i = 7; i < 100; i++) {
        for (unsigned j = 0; j < 150; j++) {
            r = r * 1664525u + 1013904223u;
            drawn[r % Size] ^= r >> 24;
        }
        commit(i & 1, i);
    }
    CHECK(!row_length(packet, 0, 0) && packet[RowLimit] == 0xa5);
    full_screen();
    static u8 tall[TallHeight * 2 * RowWidth + 1];
    u8 one[RowHeader + 20];
    finish_rows(one, sizeof one, 11, TallRows);
    encode(one + RowHeader, 2, 719);
    one[RowHeader + 2] = RowBlocks * 2 - 1;
    one[RowHeader + 3] = RowBlocks * 2;
    memset(one + RowHeader + 4, 0x73, 16);
    CHECK(!apply_rows(tall, one, sizeof one, 11, 1));
    wide_screen = tall_screen = 1;
    CHECK(apply_rows(tall, one, sizeof one, 11, 1));
    CHECK(tall[sizeof tall - 2] == 0x73 && !tall[sizeof tall - 1]);
    encode(one + RowHeader, 2, 720);
    CHECK(!apply_rows(tall, one, sizeof one, 11, 1));
    encode(one + RowHeader, 2, 0);
    finish_rows(one, sizeof one, 11, ScreenRows);
    CHECK(!row_length(one, 11, 1));
    finish_rows(one, TallLimit + 1, 11, TallRows);
    CHECK(!row_length(one, 11, 1));
    quit(0);
}
