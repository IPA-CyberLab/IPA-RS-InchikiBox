#include "../src/cabselect.h"
// Each CFDATA block intersects a different set of files. File C crosses
// two block boundaries, while the last block contains parts of C, D and E.
static const unsigned file_lengths[] = {6, 3, 8, 4, 2};
enum { Members = 5, TotalBytes = 23 };
static unsigned selection_media(u8 *blob) {
    unsigned at = 44, pos = 0;
    encode(blob, 4, 0x4643534d);
    blob[16] = at;
    blob[24] = 3;
    blob[25] = blob[26] = blob[42] = 1;
    blob[28] = Members;
    blob[40] = 4;
    for (unsigned i = 0; i < Members; i++) {
        encode(blob + at, 4, file_lengths[i]);
        encode(blob + at + 4, 4, pos);
        blob[at + 16] = 'A' + i;
        at += 18;
        pos += file_lengths[i];
    }
    CHECK(pos == TotalBytes);
    encode(blob + 36, 4, at);
    unsigned raw[] = {4, 8, 4, 7};
    pos = 0;
    for (unsigned i = 0; i < 4; i++) {
        begin(3);
        for (unsigned j = 0; j < raw[i]; j++)
            letter('a' + pos++);
        letter(256);
        unsigned n = bytes();
        CHECK(at + 8 + n <= 256);
        encode(blob + at, 4, cab_checksum(wire, n) ^ (n | raw[i] << 16));
        encode(blob + at + 4, 2, n);
        encode(blob + at + 6, 2, raw[i]);
        memcpy(blob + at + 8, wire, n);
        at += 8 + n;
    }
    CHECK(pos == TotalBytes);
    encode(blob + 8, 4, at);
    return at;
}
static void selection_case(u8 *blob, unsigned bytes, unsigned selected, unsigned copies) {
    u8 storage[TotalBytes + 2], output[TotalBytes + 1];
    memset(storage, 0x5a, sizeof storage);
    memset(output, 0x9b, sizeof output);
    unsigned used = 0;
    for (unsigned i = 0; i < Members; i++)
        if (copies & (1u << i))
            used += file_lengths[i];
    CabCopies c = {.data = storage + 1, .capacity = used};
    // Destination order need not match File.Sequence. Exact capacity must
    // also suffice if a second destination repeats every request.
    for (unsigned i = Members; i--;) {
        unsigned n = file_lengths[i];
        if (copies & (1u << i)) {
            CHECK(cab_reserve_copy(&c, i, n));
            CHECK(cab_reserve_copy(&c, i, n));
            CHECK(!cab_reserve_copy(&c, i, n + 1));
        }
        CHECK(!cab_copy_bytes(&c, i, n));
    }
    CHECK(c.used == used && !cab_reserve_copy(&c, Members, 1));
    CHECK(!cab_reserve_copy(&c, CabSelectedFiles, 1));
    CabSelection s = {.folder = &folder,
                      .store = receive,
                      .dest = output,
                      .copies = used ? &c : 0,
                      .mask = selected};
    CHECK(!cab_open(&folder, cab_memory, blob, bytes));
    CHECK(!cab_extract(&folder, cab_selection_block, &s));
    unsigned source = 0, written = 0;
    for (unsigned i = 0; i < Members; i++) {
        unsigned n = file_lengths[i];
        const u8 *p = cab_copy_bytes(&c, i, n);
        CHECK(!!p == !!(copies & (1u << i)));
        CHECK(!cab_copy_bytes(&c, i, n - 1));
        for (unsigned j = 0; j < n; j++) {
            unsigned expected = 'a' + source++;
            if (p)
                CHECK(p[j] == expected);
            if (selected & (1u << i))
                CHECK(output[written++] == expected);
        }
    }
    CHECK(s.read == TotalBytes && s.written == written && output[written] == 0x9b);
    CHECK(storage[0] == 0x5a && storage[used + 1] == 0x5a);
}
static void selection_tests(void) {
    u8 blob[256] = {0};
    unsigned size = selection_media(blob);
    // For every file: skipped, installed only, or installed and copied.
    unsigned cases = 0;
    for (unsigned mask = 0; mask < (1u << Members); ++mask)
        for (unsigned copies = mask;; copies = (copies - 1) & mask) {
            selection_case(blob, size, mask, copies);
            cases++;
            if (!copies)
                break;
        }
    CHECK(cases == 243);
    CabCopies c = {.data = decoded, .capacity = 6};
    CHECK(!cab_reserve_copy(&c, 0, 7) && !c.used);
    CHECK(cab_reserve_copy(&c, 0, 6));
    CabSelection s = {.folder = &folder, .store = receive, .dest = prior, .copies = &c, .mask = 1};
    CHECK(cab_selection_block(&s, 1, wire, 2) == CabBad);
    CHECK(cab_selection_block(&s, 0, wire, TotalBytes + 1) == CabBad);
    CHECK(cab_selection_block(&s, 0, wire, 6) == 112);
    CHECK(!s.read && !s.written && !c.files[0].captured);
    s.dest = prior + 1;
    CHECK(!cab_selection_block(&s, 0, wire, 4));
    CHECK(!cab_copy_bytes(&c, 0, 6));
    CHECK(cab_selection_block(&s, 0, wire, 4) == CabBad);
    c.capacity--;
    CHECK(cab_selection_block(&s, 4, wire, 2) == CabBad);
    CHECK(!cab_copy_bytes(&c, 0, 6));
}
