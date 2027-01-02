#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/encoding.h"
#include "../src/cabinet.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static ZipState z;
static u8 wire[ZipInput + 1], decoded[ZipWindow + 1], prior[ZipWindow];
static unsigned bits;
static void send_bits(unsigned x, unsigned n) {
    CHECK(bits + n <= 8 * ZipInput);
    for (unsigned j = 0; j < n; j++) {
        wire[bits / 8] |= ((x >> j) & 1) << (bits % 8);
        bits++;
    }
}
static void code(unsigned x, unsigned n) {
    while (n)
        send_bits(x >> --n, 1);
}
static void letter(unsigned v) {
    if (v < 144)
        code(v + 48, 8);
    else if (v < 256)
        code(v + 256, 9);
    else if (v < 280)
        code(v - 256, 7);
    else
        code(v - 88, 8);
}
static void begin(unsigned header) {
    memset(wire, 0, sizeof(wire));
    wire[0] = 'C';
    wire[1] = 'K';
    bits = 16;
    send_bits(header, 3);
}
static unsigned bytes(void) {
    return (bits + 7) / 8;
}
static void rejects(unsigned n, unsigned expected) {
    unsigned previous = z.valid;
    memcpy(prior, z.history, previous);
    decoded[expected] = 0xb7;
    CHECK(!mszip(&z, wire, n, decoded, expected));
    CHECK(decoded[expected] == 0xb7 && z.valid == previous);
    for (unsigned i = 0; i < previous; i++)
        CHECK(z.history[i] == prior[i]);
}
// Include an empty span and an odd span. A two-byte refill may have
// read the next header already. It must survive a zero-sized block.
static void mixed(void) {
    for (unsigned n = 0; n <= 19; ++n) {
        z.valid = 0;
        begin(0);
        send_bits(0, 5);
        send_bits(n, 16);
        send_bits(n ^ 0xffff, 16);
        for (unsigned i = 0; i < n; i++)
            send_bits(i + 11, 8);
        send_bits(3, 3);
        letter('Y');
        letter(256);
        CHECK(mszip(&z, wire, bytes(), decoded, n + 1));
        CHECK(z.valid == n + 1 && decoded[n] == 'Y');
        for (unsigned i = 0; i < n; ++i)
            CHECK(decoded[i] == i + 11);
        rejects(bytes() - 1, n + 1);
        rejects(bytes(), n);
        rejects(bytes() + 1, n + 1);
    }
}
static void stored(void) {
    z.valid = 0;
    begin(1);
    send_bits(0, 5);
    send_bits(ZipWindow, 16);
    send_bits(ZipWindow ^ 0xffff, 16);
    for (unsigned i = 0; i < ZipWindow; i++)
        send_bits(i, 8);
    CHECK(mszip(&z, wire, bytes(), decoded, ZipWindow));
    CHECK(z.valid == ZipWindow);
    for (unsigned i = 0; i < ZipWindow; i++)
        CHECK(decoded[i] == (u8)i);
    wire[5] ^= 1;
    rejects(bytes(), ZipWindow);
    wire[5] ^= 1;
    rejects(bytes() - 1, ZipWindow);
    rejects(bytes(), ZipWindow - 1);
    // The very first output is 258 bytes from the far edge of the window.
    begin(3);
    letter(285);
    code(29, 5);
    send_bits(8191, 13);
    letter(256);
    CHECK(mszip(&z, wire, bytes(), decoded, 258) && z.valid == ZipWindow);
    for (unsigned i = 0; i < 258; i++)
        CHECK(decoded[i] == (u8)i);
    CHECK(z.history[0] == 2 && z.history[ZipWindow - 1] == 1);
    z.valid = ZipWindow - 1;
    rejects(bytes(), 258);
}
static void fixed(void) {
    z.valid = 0;
    begin(2);
    letter('X');
    letter('Y');
    letter('Z');
    letter(256);
    send_bits(3, 3);
    letter(258); // Four bytes with distance three.
    code(2, 5);
    letter(256);
    CHECK(mszip(&z, wire, bytes(), decoded, 7));
    CHECK(z.valid == 7);
    for (unsigned i = 0; i < 7; i++)
        CHECK(decoded[i] == 'X' + i % 3);
    begin(3);
    letter(269); // 19 + 2 extra = 21, starting two bytes before this block.
    send_bits(2, 2);
    code(1, 5);
    letter(256);
    CHECK(mszip(&z, wire, bytes(), decoded, 21));
    for (unsigned i = 0; i < 21; i++)
        CHECK(decoded[i] == (i % 2 ? 'X' : 'Z'));
    z.valid = 0;
    rejects(bytes(), 21);
    begin(3);
    for (unsigned i = 0; i < 256; i++)
        letter(i);
    letter(256);
    CHECK(mszip(&z, wire, bytes(), decoded, 256));
    for (unsigned i = 0; i < 256; i++)
        CHECK(decoded[i] == i);
    rejects(bytes(), 255);
    rejects(bytes(), 257);
    rejects(bytes() + 1, 256);
    wire[0] = 0;
    rejects(bytes(), 256);
    begin(3);
    letter(286);
    rejects(bytes(), 1);
    begin(3);
    letter(257);
    code(30, 5);
    rejects(bytes(), 3);
    begin(7);
    rejects(bytes() + 1, 4);
}
// Exercise every length/distance symbol pair at the edge of each range.
// Derive ranges arithmetically instead of reusing the decoder tables.
static void ranges(void) {
    enum { Region = 65536 };
    long mapped = sys(Map, 0, 3 * Region, 3, 0x22, -1);
    CHECK(mapped > 0);
    CHECK(!call(UnmapHost, mapped, Region, 0));
    CHECK(!call(UnmapHost, mapped + 2 * Region, Region, 0));
    u8 *end = (u8 *)(mapped + 2 * Region);
    for (unsigned a = 0; a < 29; a++) {
        unsigned le = a < 8 || a == 28 ? 0 : a / 4 - 1;
        unsigned lb = a < 8 ? a + 3 : a == 28 ? 258 : 3 + ((4 + (a % 4)) << le);
        unsigned extra = (1u << le) - 1 - (a == 27);
        unsigned n = lb + extra;
        for (unsigned b = 0; b < 30; b++) {
            unsigned de = b < 4 ? 0 : b / 2 - 1;
            unsigned db = b < 4 ? b + 1 : 1 + ((2 + b % 2) << de);
            unsigned d = db + (1u << de) - 1;
            z.valid = ZipWindow;
            for (unsigned i = 0; i < ZipWindow; i++)
                z.history[i] = i * 37 + 11;
            begin(3);
            unsigned before = (a + b) % 17;
            for (unsigned i = 0; i < before; i++)
                letter(172 + i);
            letter(257 + a);
            send_bits(extra, le);
            code(b, 5);
            send_bits((1u << de) - 1, de);
            letter(256);
            decoded[before + n] = 0xb7;
            CHECK(mszip(&z, wire, bytes(), decoded, before + n));
            CHECK(decoded[before + n] == 0xb7);
            for (unsigned i = 0; i < before; i++)
                CHECK(decoded[i] == 172 + i);
            for (unsigned i = before; i < before + n; i++) {
                unsigned value = i < d ? (u8)((ZipWindow + i - d) * 37 + 11) : decoded[i - d];
                CHECK(decoded[i] == value);
            }
            // Repeat every range with the exact output endpoint against
            // an unmapped region. A wider store cannot use spare padding.
            u8 *edge = end - (before + n);
            edge[-1] = 0xb7;
            z.valid = ZipWindow;
            for (unsigned i = 0; i < ZipWindow; ++i)
                z.history[i] = i * 37 + 11;
            CHECK(mszip(&z, wire, bytes(), edge, before + n));
            CHECK(edge[-1] == 0xb7);
            for (unsigned i = 0; i < before + n; ++i)
                CHECK(edge[i] == decoded[i]);
        }
    }
    CHECK(!call(UnmapHost, mapped + Region, Region, 0));
}
static void dynamic(void) {
    begin(5);
    send_bits(1, 5);
    send_bits(0, 5);
    send_bits(14, 4);
    // A complete length alphabet for 0, 1, 2 and 18. The literal tree
    // has A=0, end=10, len3=11. The sole distance symbol is zero.
    for (unsigned i = 0; i < 18; i++)
        send_bits(i == 2 || i == 3 || i == 15 || i == 17 ? 2 : 0, 3);
    code(3, 2);
    send_bits(65 - 11, 7);
    code(1, 2);
    code(3, 2);
    send_bits(138 - 11, 7);
    code(3, 2);
    send_bits(52 - 11, 7);
    code(2, 2);
    code(2, 2);
    code(1, 2);
    code(0, 1);
    code(3, 2);
    code(0, 1);
    code(2, 2);
    z.valid = 0;
    CHECK(mszip(&z, wire, bytes(), decoded, 4));
    for (unsigned i = 0; i < 4; i++)
        CHECK(decoded[i] == 'A');
    for (unsigned i = 0; i < bytes(); i++)
        rejects(i, 4);
    rejects(ZipInput + 1, 4);
    begin(5);
    send_bits(31, 5);
    send_bits(0, 9);
    rejects(bytes(), 4);
    begin(5);
    send_bits(0, 14);
    send_bits(0, 12);
    rejects(bytes(), 4);
    // Incomplete and oversubscribed trees.
    u8 widths[16] = {1, 1, 1};
    CHECK(!zip_make(&z.letters, widths, 3, ZipLiteral));
    widths[0] = 2;
    CHECK(!zip_make(&z.letters, widths, 1, ZipLiteral));
    // Decode a full-depth 15-bit symbol via the slow path.
    for (unsigned i = 0; i < 15; i++)
        widths[i] = i + 1;
    widths[15] = 15;
    CHECK(zip_make(&z.letters, widths, 16, ZipLiteral));
    const u8 all[] = {255, 255};
    ZipReader r = {.p = all, .left = 2};
    CHECK(zip_symbol(&r, &z.letters) == 15 && r.bits == 1 && !r.bad);
}
static Cabinet folder;
static u32 receive(void *dest, unsigned offset, const u8 *p, unsigned n) {
    CHECK(offset + n <= ZipWindow);
    memcpy((u8 *)dest + offset, p, n);
    return dest == prior ? 112 : 0;
}
static u32 cabinet_test(unsigned bytes) {
    u32 status = cab_open(&folder, cab_memory, wire, bytes);
    return status ? status : cab_extract(&folder, receive, decoded);
}
#include "cabselect.h"
#include "../src/cabgroup.h"
static ZipPackets packets;
static ZipOutput blocks;
static ZipDecoder stream;
static unsigned submissions, rejectAt;
static int submit_frames(const ZipCommand *cmd) {
    if (++submissions == rejectAt)
        return 0;
    return zip_decode_group(&stream, cmd, &packets, &blocks, sizeof wire);
}
static u32 grouped_extract(u8 *source, unsigned total, unsigned reject, void *dest) {
    memset(&stream, 0, sizeof stream);
    submissions = 0;
    rejectAt = reject;
    u32 status = cab_open(&folder, cab_memory, source, total);
    return status ? status : cab_grouped(&folder, receive, dest, &packets, &blocks, submit_frames);
}
static void grouped(void) {
    // One literal block and references to the previous dictionary,
    // including the first element of a second batch.
    enum { Count = ZipGroup + 1 };
    u8 blob[512] = {0};
    encode(blob, 4, 0x4643534d);
    blob[16] = 44;
    blob[24] = 3;
    blob[25] = blob[26] = blob[28] = 1;
    blob[36] = 62;
    blob[40] = Count;
    blob[42] = 1;
    blob[44] = 3 * Count;
    blob[60] = 'A';
    unsigned at = 62;
    for (unsigned i = 0; i < Count; ++i) {
        begin(3);
        if (i) {
            letter(257);
            code(2, 5);
        } else {
            letter('a');
            letter('b');
            letter('c');
        }
        letter(256);
        unsigned n = bytes();
        encode(blob + at + 4, 2, n);
        encode(blob + at + 6, 2, 3);
        encode(blob + at, 4, cab_checksum(wire, n) ^ (n | 3u << 16));
        memcpy(blob + at + 8, wire, n);
        at += 8 + n;
    }
    encode(blob + 8, 4, at);
    CHECK(!grouped_extract(blob, at, 0, decoded));
    CHECK(stream.blocks == Count && stream.produced == 3 * Count && submissions == 2);
    for (unsigned i = 0; i < 3 * Count; ++i)
        CHECK(decoded[i] == (u8)('a' + i % 3));
    CHECK(cab_grouped(&folder, receive, decoded, &packets, &blocks, submit_frames) == CabBad);
    CHECK(!cab_open(&folder, cab_memory, blob, at) && !cab_extract(&folder, receive, prior + 1));
    for (unsigned i = 0; i < 3 * Count; ++i)
        CHECK(decoded[i] == prior[1 + i]);
    CHECK(grouped_extract(blob, at, 0, prior) == 112 && submissions == 1);
    memset(decoded, 0xcc, sizeof decoded);
    CHECK(grouped_extract(blob, at, 2, decoded) == CabBad && submissions == 2);
    CHECK(decoded[3 * ZipGroup] == 0xcc);
    blob[at - 2] ^= 0x80;
    CHECK(grouped_extract(blob, at, 0, decoded) == CabCheck && submissions == 1);
    blob[at - 2] ^= 0x80;
    encode(blob + 8, 4, at + 1);
    CHECK(grouped_extract(blob, at + 1, 0, decoded) == CabBad);
    encode(blob + 8, 4, at - 1);
    CHECK(grouped_extract(blob, at - 1, 0, decoded) == CabBad);

    ZipCommand valid = {.count = 1, .encoded = {bytes()}, .plain = {3}};
    for (unsigned i = 0; i < 11; ++i) {
        stream = (ZipDecoder){0};
        ZipCommand cmd = valid;
        unsigned limit = sizeof wire;
        switch (i) {
        case 0: cmd.count = 0; break;
        case 1: cmd.count = ZipGroup + 1; break;
        case 2: cmd.encoded[0] = 0; break;
        case 3: cmd.encoded[0] = ZipInput + 1; break;
        case 4: cmd.plain[0] = 0; break;
        case 5: cmd.plain[0] = ZipWindow + 1; break;
        case 6: stream.blocks = ZipBlockLimit; break;
        case 7: stream.consumed = limit - bytes() + 1; break;
        case 8: stream.produced = CabLimit - 2; break;
        case 9: cmd.count = 2; break; // invalid last entry
        case 10: break; // no dictionary
        }
        memcpy(packets.bytes[0], wire, bytes());
        CHECK(!zip_decode_group(&stream, &cmd, &packets, &blocks, limit));
        CHECK(!stream.history.valid);
    }
}
static void cabinets(void) {
    memset(wire, 0, sizeof wire);
    encode(wire, 4, 0x4643534d);
    wire[8] = 73;
    wire[16] = 44;
    wire[24] = 3;
    wire[25] = wire[26] = wire[28] = 1;
    wire[36] = 62;
    wire[40] = 1;
    wire[44] = 3;
    wire[60] = 'A';
    wire[66] = wire[68] = 3;
    wire[70] = 1;
    wire[71] = 2;
    wire[72] = 3;
    // Header bytes grouped little-endian, then a three-byte remainder.
    encode(wire + 62, 4, 0x30003 ^ 0x010203);
    CHECK(!cabinet_test(73));
    CHECK(decoded[0] == 1 && decoded[1] == 2 && decoded[2] == 3);
    CHECK(cab_extract(&folder, receive, decoded) == CabBad);
    CHECK(!cab_open(&folder, cab_memory, wire, 73));
    CHECK(cab_extract(&folder, receive, prior) == 112);
    for (unsigned n = 0; n < 73; n++)
        CHECK(cabinet_test(n) != 0);
    wire[72] = 4;
    CHECK(cabinet_test(73) == CabCheck);
    wire[72] = 3;
    wire[60] = '/';
    CHECK(cabinet_test(73) == CabBad);
    wire[60] = 'A';
    wire[30] = 1;
    CHECK(cabinet_test(73) == CabUnknown);
    wire[30] = 0;
    wire[42] = 3;
    CHECK(cabinet_test(73) == CabUnknown);
    wire[43] = 18;
    CHECK(cabinet_test(73) == CabUnknown);
    CHECK(cab_open_range(&folder, cab_memory, wire, 73, 73, 1) == CabOk);
    CHECK(cab_extract(&folder, receive, decoded) != CabOk);
    wire[43] = 0;
    wire[42] = 0;
    wire[48] = 1;
    CHECK(cabinet_test(73) == CabBad);
    wire[48] = 0;
    wire[68] = 4;
    CHECK(cabinet_test(73) == CabBad);
    wire[68] = 3;
    wire[8] = 74;
    CHECK(cabinet_test(74) == CabBad);
    wire[8] = 73;
    wire[66] = 0xff;
    CHECK(cabinet_test(73) == CabBad);
    wire[66] = 3;
    CHECK(!cabinet_test(73));
}
// Optional host measurement. Use only synthetic RFC 1951 data. No
// clock thresholds are used by the ordinary correctness tests.
static u64 process_time(void) {
    long t[2];
    CHECK(!call(Clock, 2, t, 0));
    return (u64)t[0] * 1000000000ul + t[1];
}
static void field(u64 n, char end) {
    u8 text[24];
    unsigned pos = sizeof text;
    text[--pos] = end;
    do {
        text[--pos] = '0' + n % 10;
        n /= 10;
    } while (n);
    CHECK(call(Write, 1, text + pos, sizeof text - pos) == (long)(sizeof text - pos));
}
static void throughput(unsigned literals) {
    unsigned at = 0;
    if (literals) {
        begin(3);
        while (at + literals + 16 <= ZipWindow) {
            for (unsigned i = 0; i < literals; ++i) {
                prior[at] = '0' + at % 63;
                letter(prior[at++]);
            }
            letter(267);
            send_bits(1, 1); // length 16
            code(3, 5);      // distance 4
            for (unsigned i = 0; i < 16; ++i, ++at)
                prior[at] = prior[at - 4];
        }
        while (at < ZipWindow)
            letter(prior[at++] = 23);
        letter(256);
    } else {
        begin(1);
        send_bits(0, 5);
        send_bits(ZipWindow, 16);
        send_bits(ZipWindow ^ 0xffff, 16);
        for (; at < ZipWindow; ++at)
            send_bits(prior[at] = (u8)(17 * at), 8);
    }
    unsigned count = bytes();
    z.valid = 0;
    u64 start = process_time();
    for (unsigned i = 0; i < 32000; ++i) {
        CHECK(mszip(&z, wire, count, decoded, ZipWindow));
        CHECK(decoded[i] == prior[i]);
    }
    u64 cost = process_time() - start;
    for (unsigned i = 0; i < ZipWindow; ++i)
        CHECK(decoded[i] == prior[i] && z.history[i] == prior[i]);
    field(literals, ' ');
    field(count, ' ');
    field(32000 * ZipWindow, ' ');
    field(cost, '\n');
}
void boot(u64 *args) {
    if (args[0] == 2) {
        const char flag[] = "--profile", *option = (const char *)args[2];
        for (unsigned i = 0; i < sizeof flag; ++i)
            CHECK(flag[i] == option[i]);
        for (unsigned n = 0; n <= 16; n = n ? 2 * n : 4)
            throughput(n);
        quit(0);
    }
    CHECK(args[0] == 1);
    cabinets();
    grouped();
    selection_tests();
    mixed();
    stored();
    fixed();
    ranges();
    dynamic();
    quit(0);
}
