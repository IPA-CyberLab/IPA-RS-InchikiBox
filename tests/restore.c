#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/geometry.h"
#include "../src/restore.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static u8 packet[TallFrame], before[TallFrame], target[TallFrame], image[TallFrame];
static void same(const u8 *a, const u8 *b) {
    for (unsigned i = 0; i < FrameSize; i++)
        CHECK(a[i] == b[i]);
}
static void reject(unsigned n, unsigned seq) {
    CHECK(!restore_frame(target, packet, n, seq));
    same(target, before);
}
static void check(void) {
    memset(target, 0xa7, FrameSize);
    memcpy(before, target, FrameSize);
    memset(image, 0x42, FrameSize);
    memcpy(image, ppm_header(), PpmHeader);
    image[PpmHeader + 42] = 0;
    image[FrameSize - 5] = 0x11;
    unsigned n = encode_frame(packet, image, 0, 1);
    CHECK(packet[2] == (tall_screen ? 3 : wide_screen ? 2 : 1));
    if (wide_screen) {
        packet[2] = tall_screen ? 2 : 3;
        reject(n, 1);
        packet[2] = tall_screen ? 3 : 2;
    }
    CHECK(packet[3] == FullRgb && update_length(packet, 1) == n &&
          (tall_screen ? n == 255 : n < 200));
    for (unsigned i = 0; i < n; i++) {
        if (i >= UpdateHeader)
            encode(packet + 4, 4, i - UpdateHeader);
        reject(i, 1);
    }
    encode(packet + 4, 4, n - UpdateHeader);
    for (unsigned i = 0; i < UpdateHeader; i++) {
        packet[i] ^= 0xff;
        reject(n, 1);
        packet[i] ^= 0xff;
    }
    reject(n, 2);
    packet[3] = DeltaRgb;
    reject(n, 1);
    packet[3] = FullRgb;
    // A forbidden skip, then a reserved tag in the second record.
    u8 tag = packet[18];
    packet[18] = 0x80;
    reject(n, 1);
    packet[18] = 0xc0;
    reject(n, 1);
    packet[18] = tag;
    CHECK(restore_frame(target, packet, n, 1));
    same(target, image);
    memcpy(before, target, FrameSize);
    n = encode_frame(packet, image, before, 2);
    CHECK(packet[3] == DeltaRgb);
    CHECK(restore_frame(target, packet, n, 2));
    same(target, image);
    encode(packet + n - 2, 2, 0xbfff);
    reject(n - 1, 2);
    encode(packet + n, 2, 0x8000);
    encode(packet + 4, 4, n + 2 - UpdateHeader);
    reject(n + 2, 2);
    encode(packet + 8, 4, 0);
    reject(n + 2, 0);
    for (unsigned i = PpmHeader; i < FrameSize; i++)
        image[i] = (u8)i;
    n = encode_frame(packet, image, before, 3);
    CHECK(packet[3] == RawRgb && n == UpdateHeader + RgbLength);
    encode(packet + 4, 4, RgbLength - 1);
    reject(n - 1, 3);
    encode(packet + 4, 4, RgbLength);
    CHECK(restore_frame(target, packet, n, 3));
    same(target, image);
    for (unsigned i = 0; i < 50; i++) {
        memcpy(before, target, FrameSize);
        for (unsigned j = i + 1; j < PixelCount; j += i * 27 + 3)
            image[PpmHeader + 3 * j] ^= (u8)(i + 13);
        n = encode_frame(packet, image, before, i + 4);
        CHECK(restore_frame(target, packet, n, i + 4));
        same(target, image);
    }
}
void boot(void) {
    check();
    wide_screen = 1;
    check();
    tall_screen = 1;
    check();
    quit(0);
}
