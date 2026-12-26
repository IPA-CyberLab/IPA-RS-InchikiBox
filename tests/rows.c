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
    CHECK(n <= RowLimit && n == row_length(packet, seq));
    CHECK(!apply_rows(result, packet, n, seq - 1));
    CHECK(!apply_rows(result, packet, n - 1, seq));
    CHECK(apply_rows(result, packet, n, seq));
    for (unsigned row = 0; row < MaxHeight; row++) {
        unsigned start = (2 * row + owner) * MaxWidth * 3;
        for (unsigned i = start; i < start + MaxWidth * 3; i++)
            expected[i] = drawn[i];
    }
    check();
    return n;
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
            CHECK(!apply_rows(result, packet, i, 6));
    }
    encode(packet + 4, 4, n);
    for (unsigned i = 0; i < 16; i++) {
        packet[i] ^= 0xff;
        CHECK(!apply_rows(result, packet, n, 6));
        packet[i] ^= 0xff;
    }
    encode(packet + 36, 2, 0);
    CHECK(!apply_rows(result, packet, n, 6));
    encode(packet + 36, 2, MaxHeight);
    CHECK(!apply_rows(result, packet, n, 6));
    encode(packet + 36, 2, 1);
    packet[39] = 1;
    CHECK(!apply_rows(result, packet, n, 6));
    packet[39] = RowBlocks + 1;
    CHECK(!apply_rows(result, packet, n, 6));
    CHECK(result[0] == 0x55 && result[RowWidth * 2 + 16] == 0x55);
    packet[39] = 2;
    CHECK(apply_rows(result, packet, n, 6));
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
    CHECK(!row_length(packet, 0) && packet[RowLimit] == 0xa5);
    quit(0);
}
