// An independent receiver, also exercised on data read from the Unix socket.
#include "../src/updates.h"
static u8 frame[LargeFrame], packet[LargeFrame], source[LargeFrame], base[LargeFrame];
static int unpack(unsigned n, u32 serial) {
    if (n <= 12 || n > 12 + RgbLength || packet[0] != 'I' || packet[1] != 'B' ||
        packet[2] != (wide_screen ? 2 : 1) || packet[3] > 2 || decode(packet + 4, 4) != n - 12 ||
        decode(packet + 8, 4) != serial)
        return 0;
    if (serial == 1 && packet[3] == 2)
        return 0;
    memcpy(frame, ppm_header(), PpmHeader);
    if (!packet[3]) {
        if (n != 12 + RgbLength)
            return 0;
        memcpy(frame + PpmHeader, packet + 12, n - 12);
        return 1;
    }
    unsigned pos = PpmHeader;
    for (unsigned i = 12; i < n;) {
        if (n - i < 2)
            return 0;
        unsigned kind = packet[i + 1] >> 6;
        unsigned bytes = 3 * (1 + packet[i] + 256 * (packet[i + 1] & 63));
        i += 2;
        if (bytes > FrameSize - pos)
            return 0;
        if (!kind) {
            if (n - i < bytes)
                return 0;
            memcpy(frame + pos, packet + i, bytes);
            i += bytes;
        } else if (kind == 1) {
            if (n - i < 3)
                return 0;
            for (unsigned k = 0; k < bytes; k += 3)
                memcpy(frame + pos + k, packet + i, 3);
            i += 3;
        } else if (kind != 2 || packet[3] != 2)
            return 0;
        pos += bytes;
    }
    return pos == FrameSize;
}
static unsigned round_trip(unsigned serial) {
    unsigned n = encode_frame(packet, source, serial == 1 ? 0 : base, serial);
    CHECK(n < FrameSize && unpack(n, serial));
    for (unsigned i = 0; i < FrameSize; i++)
        CHECK(frame[i] == source[i]);
    memcpy(base, source, FrameSize);
    return n;
}
static void test_pixels(void) {
    memset(source, 0, FrameSize);
    memcpy(source, ppm_header(), PpmHeader);
    // 30,720 or 393,216 RGB pixels, at most 16,384 per record.
    unsigned records = wide_screen ? 24 : 2;
    unsigned skip = 12 + 2 * records;
    CHECK(round_trip(1) == 12 + 5 * records && packet[3] == 1);
    CHECK(round_trip(2) == skip && packet[3] == 2);
    CHECK(!unpack(skip, 1) && !unpack(skip, 3) && !unpack(skip - 1, 2));
    packet[2] ^= 3;
    CHECK(!unpack(skip, 2));
    packet[2] ^= 3;
    packet[3] = 1;
    CHECK(!unpack(skip, 2));
    packet[3] = 2;
    packet[13] = 0xff;
    CHECK(!unpack(skip, 2));
    source[FrameSize - 1] = 42;
    CHECK(round_trip(3) == skip + 5);
    source[PpmHeader] = 1;
    source[4096] = 2;
    CHECK(round_trip(4) < skip + 48);
    // No identical adjacent pixels. An independent full frame falls back
    // to raw when the tags would increase the wire size.
    for (unsigned i = PpmHeader; i < FrameSize; i++)
        source[i] = (u8)i;
    CHECK(round_trip(1) == 12 + RgbLength && packet[3] == 0);
    for (unsigned t = 2; t <= 40; t++) {
        for (unsigned i = t; i < PixelCount; i += t * 3) {
            source[PpmHeader + 3 * i] = (u8)(i + t);
            source[PpmHeader + 1 + 3 * i] = (u8)(t * 3);
        }
        round_trip(t);
    }
    CHECK(round_trip(1) > 12 && packet[3] != 2);
}
