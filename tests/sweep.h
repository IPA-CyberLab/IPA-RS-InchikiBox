// A normal stream larger than the random-access cache. Fragment it at
// deterministic boundaries so the reader cannot assume adjacent sectors.
#include "../src/cfbsweep.h"
static CfbSweep flow;
static CfbChain path;
static unsigned issue, inject, visits, cut;
enum { SweepItems = CfLinks + 17 };
static unsigned sweep_position(unsigned i) {
    return 32 + i + i / 97;
}
static u32 sweep_marker(CfbCursor *c, unsigned sector) {
    if (sector == issue)
        return inject;
    if (sector < c->fats)
        return CfbFat;
    if (sector < 32 || sector >= c->sectors || (sector - 32) % 98 == 97)
        return CfbFree;
    unsigned next = sector - 32 - (sector - 32) / 98 + 1;
    return next == SweepItems ? CfbEnd : sweep_position(next);
}
static u32 sweep_fetch(void *arg, u32 off, u8 *out, u32 n) {
    CfbCursor *c = arg;
    CHECK(off >= c->sector && off < c->size && n && n <= c->size - off && n <= CfWindow);
    if (++visits == cut)
        return c->size - 512;
    unsigned sector = off / c->sector - 1;
    if (sector < c->fats) {
        CHECK(!(off % 4) && !(n % 4) && (off % c->sector) + n <= c->sector);
        for (unsigned i = 0; i < n; i += 4)
            encode(out + i, 4, sweep_marker(c, (off + i - c->sector) / 4));
    } else {
        for (unsigned i = 0; i < n; i++) {
            unsigned at = (off + i) / c->sector - 1;
            CHECK(at >= 32 && (at - 32) % 98 != 97);
            out[i] = at + (off + i) % c->sector;
        }
    }
    return c->size;
}
static unsigned sweep_start(unsigned sector) {
    CfbCursor *c = &cursor;
    memset(c, 0, sizeof(*c));
    c->sector = sector;
    c->divided = sector / 4;
    c->sectors = sweep_position(SweepItems);
    c->fats = (c->sectors + c->divided - 1) / c->divided;
    c->size = (c->sectors + 1) * sector;
    c->arg = c;
    c->fetch = sweep_fetch;
    for (unsigned i = 0; i < c->fats; i++) {
        c->fat[i] = i;
        CHECK(cf_reserve(c, i));
    }
    path = (CfbChain){.next = 32, .length = SweepItems};
    visits = cut = 0;
    issue = CfbFree;
    return SweepItems * sector - 33;
}
static void sweep_test(unsigned sector) {
    unsigned length = sweep_start(sector);
    u8 buf[6007];
    // Reuse a random-access prefix and preserve it for later queries.
    CHECK(cf_chain(&cursor, &path, 3 * sector, buf, 4));
    CHECK(!cf_sweep_begin(&flow, &cursor, &path, length - sector, sweep_fetch, &cursor));
    CHECK(cf_sweep_begin(&flow, &cursor, &path, length, sweep_fetch, &cursor));
    CHECK(!cf_sweep_read(&flow, length, buf, 1));
    for (unsigned pos = 0; pos < length;) {
        unsigned n = length - pos;
        if (n > sizeof(buf))
            n = sizeof(buf);
        CHECK(cf_sweep_read(&flow, pos, buf, n));
        for (unsigned i = 0; i < n; i++)
            CHECK(buf[i] == (u8)(sweep_position((pos + i) / sector) + (pos + i) % sector));
        pos += n;
    }
    CHECK(!cf_sweep_read(&flow, length - 1, buf, 1));
    CHECK(cf_sweep_read(&flow, length, buf, 0));
    CHECK(visits < 256 && path.used == CfLinks && flow.next == CfbEnd);
    CHECK(cf_chain(&cursor, &path, (CfLinks - 1) * sector, buf, 4));
    CHECK(buf[0] == (u8)sweep_position(CfLinks - 1));
    CHECK(!cf_chain(&cursor, &path, CfLinks * sector, buf, 4) && cursor.limit);
    for (unsigned i = 0; i < 8; i++) {
        length = sweep_start(sector);
        CHECK(cf_sweep_begin(&flow, &cursor, &path, length, sweep_fetch, &cursor));
        issue = 41;
        switch (i) {
        case 0:
            inject = 0;
            break; // FAT sector
        case 1:
            inject = 32;
            break; // cycle
        case 2:
            inject = CfbEnd;
            break;
        case 3:
            inject = cursor.sectors;
            break;
        case 4:
            issue = 0;
            inject = CfbEnd;
            break; // corrupt FAT marker
        case 5:
            issue = sweep_position(SweepItems - 1);
            inject = 32;
            break;
        case 6:
            issue = CfbFree;
            cut = 3;
            break; // medium changed
        case 7:
            issue = CfbFree;
            CHECK(cf_reserve(&cursor, 139));
            break;
        }
        CHECK(!cf_sweep_read(&flow, length - 1, buf, 1));
        CHECK(flow.failed && !cf_sweep_read(&flow, 0, buf, 1));
        CHECK(cursor.io == (i == 6));
    }
}
