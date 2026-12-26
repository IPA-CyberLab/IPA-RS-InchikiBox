// An independent receiver, also exercised on data read from the Unix socket.
#include "../src/updates.h"
static u8 frame[FrameSize], packet[FrameSize], source[FrameSize], base[FrameSize];
static int unpack(unsigned n, u32 serial) {
    if (n <= 12 || n > 12 + 320 * 96 * 3 || packet[0] != 'I' || packet[1] != 'B' ||
        packet[2] != 1 || packet[3] > 2 || decode(packet + 4, 4) != n - 12 ||
        decode(packet + 8, 4) != serial)
        return 0;
    if (serial == 1 && packet[3] == 2)
        return 0;
    memcpy(frame, header, sizeof header - 1);
    if (!packet[3]) {
        if (n != 12 + 320 * 96 * 3)
            return 0;
        memcpy(frame + 14, packet + 12, n - 12);
        return 1;
    }
    unsigned pos = 14;
    for (unsigned i = 12; i < n;) {
        if (n - i < 2)
            return 0;
        unsigned kind = packet[i + 1] >> 6;
        unsigned bytes = 3 * (1 + packet[i] + 256 * (packet[i + 1] & 63));
        i += 2;
        if (bytes > sizeof frame - pos)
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
    return pos == sizeof frame;
}
static unsigned round_trip(unsigned serial) {
    unsigned n = encode_frame(packet, source, serial == 1 ? 0 : base, serial);
    CHECK(n < sizeof packet && unpack(n, serial));
    for (unsigned i = 0; i < sizeof source; i++)
        CHECK(frame[i] == source[i]);
    memcpy(base, source, sizeof source);
    return n;
}
static void test_pixels(void) {
    memcpy(source, header, 14);
    CHECK(round_trip(1) == 22 && packet[3] == 1);
    CHECK(round_trip(2) == 16 && packet[3] == 2);
    CHECK(!unpack(16, 1) && !unpack(16, 3) && !unpack(15, 2));
    packet[3] = 1;
    CHECK(!unpack(16, 2));
    packet[3] = 2;
    packet[13] = 0xff;
    CHECK(!unpack(16, 2));
    source[FrameSize - 1] = 42;
    CHECK(round_trip(3) == 21);
    source[14] = 1;
    source[4096] = 2;
    CHECK(round_trip(4) < 64);
    // No identical adjacent pixels. An independent full frame falls back
    // to raw when the tags would increase the wire size.
    for (unsigned i = 14; i < FrameSize; i++)
        source[i] = (u8)i;
    CHECK(round_trip(1) == 12 + 320 * 96 * 3 && packet[3] == 0);
    for (unsigned t = 2; t <= 40; t++) {
        for (unsigned i = t; i < 320 * 96; i += t * 3) {
            source[14 + 3 * i] = (u8)(i + t);
            source[15 + 3 * i] = (u8)(t * 3);
        }
        round_trip(t);
    }
    CHECK(round_trip(1) > 12 && packet[3] != 2);
}
