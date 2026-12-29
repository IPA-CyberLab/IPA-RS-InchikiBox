// Test-only, standalone host helper. Expand our own v3 MSI with
// unallocated sectors. Keep every stream and all original sector IDs.
// A separate mode checks the archive without using the broker's CRC,
// disk reader, or SHA-256 implementation.
#include "../../src/linux.h"
#include "../../src/bytes.h"
#include "../../src/encoding.h"
enum { Max = 256 * 1024 * 1024, PageBytes = 65536, HeaderBytes = 262144 };
static u8 file[4 * 1024 * 1024], row[PageBytes + 4], zeros[PageBytes];
static void require(int ok) {
    if (!ok)
        quit(1);
}
static unsigned count(const char *s) {
    unsigned n = 0;
    while (*s) {
        require(*s >= '0' && *s <= '9' && n <= Max / 10);
        n = 10 * n + *s++ - '0';
    }
    require(n && n <= Max);
    return n;
}
static void copy(unsigned op, u8 *data, unsigned n) {
    while (n) {
        long done = call(op, op == Read ? 0 : 1, data, n);
        if (done == -4)
            continue;
        require(done > 0);
        n -= done;
        data += done;
    }
}
static void image(unsigned size) {
    unsigned used = 0;
    for (;;) {
        require(used < sizeof file);
        long n = call(Read, 0, file + used, sizeof file - used);
        if (n == -4)
            continue;
        require(n >= 0);
        if (!n)
            break;
        used += n;
    }
    require(used >= 1536 && !(used % 512) && !(size % 512) && size > used);
    require(decode(file + 26, 2) == 3 && decode(file + 30, 2) == 9 && !decode(file + 72, 4));
    unsigned prior = decode(file + 44, 4), sectors = size / 512 - 1;
    unsigned fats = (sectors + 127) / 128;
    require(prior && prior <= 109 && fats > 109 && prior * 128 >= used / 512 - 1);
    unsigned ext = (fats - 109 + 126) / 127;
    unsigned difat = sectors - ext, first = difat - (fats - prior);
    require(first >= prior * 128);
    encode(file + 44, 4, fats);
    encode(file + 68, 4, difat);
    encode(file + 72, 4, ext);
    for (unsigned i = prior; i < 109; ++i)
        encode(file + 76 + i * 4, 4, first + i - prior);
    copy(Write, file, used);
    for (unsigned left = (first + 1) * 512 - used; left;) {
        unsigned n = left < PageBytes ? left : PageBytes;
        copy(Write, zeros, n);
        left -= n;
    }
    for (unsigned fat = prior; fat < fats; ++fat) {
        for (unsigned i = 0; i < 128; ++i) {
            unsigned sector = fat * 128 + i;
            u32 value = ~0u;
            if (sector >= first && sector < sectors)
                value = sector < difat ? ~2u : ~3u;
            encode(row + 4 * i, 4, value);
        }
        copy(Write, row, 512);
    }
    for (unsigned d = 0; d < ext; ++d) {
        for (unsigned i = 0; i < 127; ++i) {
            unsigned fat = 109 + d * 127 + i;
            encode(row + 4 * i, 4, fat < fats ? first + fat - prior : ~0u);
        }
        encode(row + 508, 4, d + 1 == ext ? ~1u : difat + d + 1);
        copy(Write, row, 512);
    }
}
static void read_cache(unsigned start, unsigned bytes) {
    require(HeaderBytes <= sizeof file);
    copy(Read, file, HeaderBytes);
    unsigned end = start + bytes;
    for (unsigned i = 0; i < end; i += PageBytes) {
        copy(Read, row, sizeof row);
        if (i + PageBytes <= start)
            continue;
        unsigned offset = i < start ? start - i : 0;
        unsigned limit = end - i < PageBytes ? end - i : PageBytes;
        copy(Write, row + offset, limit - offset);
        for (unsigned k = limit; k < PageBytes; ++k)
            require(row[k] == 0);
    }
}
void boot(u64 *args) {
    if (args[0] == 2)
        image(count((const char *)args[2]));
    else {
        require(args[0] == 3);
        read_cache(count((const char *)args[2]), count((const char *)args[3]));
    }
    quit(0);
}
