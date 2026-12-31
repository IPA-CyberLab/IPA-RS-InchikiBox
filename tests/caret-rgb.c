// Observe the actual broker stream, not the worker's private surface.
// The order between clients is unconstrained. Validate all 3520 pixels
// per client on every step, including the unchanged ReleaseDC frames.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/rows.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static u8 image[TallFrame], packet[TallLimit];
static void consume(u8 *p, unsigned n) {
    while (n) {
        long got = call(Read, 0, p, n);
        CHECK(got > 0 && (u64)got <= n);
        p += got;
        n -= got;
    }
}
static int inverted(unsigned step, int x, int y) {
    switch (step) {
    case 2:
        return x >= 4 && x < 7 && y >= 6 && y < 14;
    case 3:
    case 5:
        return x >= 78 && y >= 42;
    case 7:
        return x < 4 && y >= 1 && y < 5 && (x + y) % 2 == 0;
    case 9:
        return x == 10 && y == 9;
    default:
        return 0;
    }
}
static int matches(int origin, unsigned step) {
    for (int y = 0; y < 44; y++)
        for (int x = 0; x < 80; x++) {
            unsigned pixel = decode(image + 3 * (1024 * (48 + y) + origin + x), 3);
            if (!step || step == 10) {
                if (pixel == 0x123456 || pixel == 0xedcba9)
                    return 0;
            } else if (pixel != (inverted(step, x, y) ? 0xedcba9u : 0x123456u))
                return 0;
        }
    return 1;
}
void boot(u64 *args) {
    wide_screen = 1;
    int rows = args[0] > 1;
    tall_screen = args[0] == 3;
    unsigned state[2] = {0};
    for (unsigned seq = 1; seq <= 22; seq++) {
        if (rows) {
            consume(packet, RowHeader);
            unsigned n = row_length(packet, seq, 1);
            CHECK(n >= RowHeader && n <= sizeof packet);
            consume(packet + RowHeader, n - RowHeader);
            CHECK(apply_rows(image, packet, n, seq, 1));
        } else {
            consume(packet, PpmHeader);
            for (unsigned j = 0; j < PpmHeader; j++)
                CHECK(packet[j] == ppm_header()[j]);
            consume(image, RgbLength);
        }
        for (unsigned i = 0; i < 2; ++i) {
            int x = i ? 640 : 48;
            if (matches(x, state[i]))
                continue;
            ++state[i];
            CHECK(state[i] <= 10 && matches(x, state[i]));
        }
    }
    CHECK(state[0] == 10 && state[1] == 10 && !call(Read, 0, packet, 1));
    quit(0);
}
