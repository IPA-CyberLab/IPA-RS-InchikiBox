// Emulate a sparse, near-256 MiB file with two-level DIFAT and the first
// directory sector at the far end. Materialize just its metadata.
#include "../src/msicatalog.h"
static CfbCursor cursor;
static u8 prefix[(CfFats + 48) * 512], result[CfbBytes];
static u32 extent, interruptAt;
static u32 range_fetch(void *arg, u32 off, u8 *out, u32 bytes) {
    const u8 *source = arg;
    CHECK(off <= extent && bytes <= extent - off);
    if (interruptAt && off >= interruptAt)
        return 0;
    if (source == prefix && off >= extent - 512)
        source = image + 1024, off -= extent - 512;
    else
        CHECK(off + bytes <= (source == prefix ? sizeof(prefix) : sizeof(image)));
    memcpy(out, source + off, bytes);
    return extent;
}
// A chain with adjacent sectors, a sector boundary and a backwards
// jump. No read may reach the bytes in the gaps or the final padding.
static unsigned mini_fetches, mini_seen, mini_stop;
static u32 mini_fixture(void *arg, u32 off, u8 *out, u32 bytes) {
    const unsigned *ids = arg;
    unsigned sector = cursor.sector;
    if (off < 2 * sector) {
        CHECK(off >= sector && bytes == 4 && (off % 4) == 0);
        memcpy(out, prefix + off, 4);
    } else {
        if (++mini_fetches == mini_stop)
            return 0;
        CHECK(off / sector == (off + bytes - 1) / sector);
        for (unsigned i = 0; i < bytes; ++i) {
            CHECK(mini_seen < 4 * 64 + 17);
            unsigned at = ids[mini_seen / 64] * 64 + mini_seen % 64;
            CHECK(off + i == 2 * sector + at);
            out[i] = (u8)++mini_seen;
        }
    }
    return 4 * sector;
}
static void mini_cases(unsigned sector) {
    unsigned k = sector / 64;
    unsigned ids[] = {k - 2, k - 1, k, 2, 3};
    for (unsigned fault = 0; fault < 8; ++fault) {
        memset(&cursor, 0, sizeof cursor);
        cursor.fetch = mini_fixture;
        cursor.arg = ids;
        cursor.sector = sector;
        cursor.size = 4 * sector;
        cursor.miniCount = k + 1;
        cursor.miniFat.used = cursor.miniFat.length = 1;
        cursor.miniStream.used = cursor.miniStream.length = 2;
        cursor.miniStream.ids[0] = 1;
        cursor.miniStream.ids[1] = 2;
        for (unsigned i = 0; i < 5; ++i)
            dword(prefix + sector + 4 * ids[i], i == 4 ? CfbEnd : ids[i + 1]);
        enum { Size = 4 * 64 + 17, Cost = Size + 5 * 4 + 10 };
        mini_fetches = mini_seen = mini_stop = 0;
        if (fault == 1)
            dword(prefix + sector + 4 * ids[1], ids[0]);
        if (fault == 2)
            dword(prefix + sector + 4 * ids[1], CfbEnd);
        if (fault == 3)
            dword(prefix + sector + 4 * ids[1], k + 1);
        if (fault == 4)
            dword(prefix + sector + 4 * ids[4], 1);
        if (fault == 5)
            mini_stop = 2;
        cursor.bytes = CfCredit - Cost + (fault == 6);
        cursor.calls = 2048 - 10 + (fault == 7);
        u8 out[Size + 1];
        memset(out, 0, sizeof out);
        CHECK(cf_read_mini(&cursor, ids[0], out, Size) == !fault);
        CHECK(!out[Size] && !!cursor.limit == (fault >= 6) && !!cursor.io == (fault == 5));
        if (!fault) {
            CHECK(mini_seen == Size && mini_fetches == 3);
            CHECK(cursor.calls == 2048 && cursor.bytes == CfCredit);
            for (unsigned i = 0; i < Size; ++i)
                CHECK(out[i] == (u8)(i + 1));
            CHECK(!cf_read_mini(&cursor, ids[0], out, Size));
        }
    }
}
// Adjacent Mini FAT entries in non-adjacent physical sectors. The
// payload is deliberately absent, so any unrelated read fails.
static unsigned link_reads, link_charge, fail_link;
static u32 link_fixture(void *arg, u32 off, u8 *out, u32 n) {
    CfbCursor *c = arg;
    unsigned page = off / c->sector;
    CHECK(n && n <= 32 && !(n % 4) && !(off % 4) && (page == 1 || page == 3));
    CHECK(n <= c->sector - off % c->sector);
    unsigned index = ((page == 1 ? 0 : c->sector) + off % c->sector) / 4;
    CHECK(index + n / 4 <= c->miniCount);
    link_charge += n + 1;
    CHECK(link_charge <= c->bytes);
    if (++link_reads == fail_link) {
        memset(out, 255, n);
        return 0;
    }
    for (unsigned i = 0; i < n; i += 4)
        dword(out + i, 17 + index + i / 4);
    return c->size;
}
static void linked_words(unsigned sector) {
    CfbCursor *c = &cursor;
    unsigned boundary = sector / 4;
    for (unsigned fault = 0; fault < 4; ++fault) {
        memset(c, 0, sizeof *c);
        c->fetch = link_fixture;
        c->arg = c;
        c->sector = sector;
        c->size = 4 * sector;
        c->miniCount = boundary + 5;
        c->miniFat.used = c->miniFat.length = 2;
        c->miniFat.ids[1] = 2;
        link_reads = link_charge = 0;
        fail_link = fault == 1 ? 2 : 0;
        u8 word[4];
        // With no saved credit there is no speculative read.
        CHECK(cf_chain(c, &c->miniFat, 0, word, 4));
        CHECK(decode(word, 4) == 17 && link_charge == 5 && !c->links_size);
        for (unsigned i = 0; i < 28; ++i)
            CHECK(cf_charge(c, 0));
        unsigned start = boundary - 3;
        CHECK(cf_chain(c, &c->miniFat, 4 * start, word, 4) == (fault != 1));
        if (fault == 1) {
            CHECK(c->io && !c->links_size && link_reads == 2);
            continue;
        }
        CHECK(c->links_size == 12 && link_reads == 2 && decode(word, 4) == 17 + start);
        if (fault >= 2) {
            if (fault == 2)
                c->calls = 2048;
            else
                c->bytes = CfCredit - 4;
            CHECK(!cf_chain(c, &c->miniFat, 4 * (start + 1), word, 4));
            CHECK(c->limit && link_reads == 2);
            continue;
        }
        for (unsigned i = start + 1; i < c->miniCount; ++i) {
            CHECK(cf_chain(c, &c->miniFat, 4 * i, word, 4));
            CHECK(decode(word, 4) == 17 + i && c->saved + link_charge == c->bytes);
        }
        CHECK(link_reads == 3 && c->links_size == 20 && c->calls == 37 && c->bytes == 73);
        CHECK(!cf_chain(c, &c->miniFat, 4 * c->miniCount, word, 4));
        CHECK(link_reads == 3);
    }
}
// FAT lookahead uses only credit saved by earlier transfers. The two
// FAT sectors are not adjacent and the last one is only partly used.
static u32 fat_fixture(void *arg, u32 off, u8 *out, u32 n) {
    CfbCursor *c = arg;
    unsigned page = off / c->sector;
    CHECK(n && n <= 32 && !(n % 4) && !(off % 4) && (page == 1 || page == 3));
    CHECK(n <= c->sector - off % c->sector);
    unsigned index = ((page == 1 ? 0 : c->sector) + off % c->sector) / 4;
    CHECK(index + n / 4 <= c->sectors);
    link_charge += n + 1;
    CHECK(link_charge <= c->bytes);
    if (++link_reads == fail_link) {
        memset(out, 255, n);
        return 0;
    }
    for (unsigned i = 0; i < n; i += 4)
        dword(out + i, 17 + index + i / 4);
    return c->size;
}
static void fat_words(unsigned sector) {
    CfbCursor *c = &cursor;
    unsigned boundary = sector / 4;
    for (unsigned fault = 0; fault < 4; ++fault) {
        memset(c, 0, sizeof *c);
        c->fetch = fat_fixture;
        c->arg = c;
        c->sector = sector;
        c->divided = boundary;
        c->sectors = boundary + 5;
        c->size = (c->sectors + 1) * sector;
        c->fats = 2;
        c->fat[1] = 2;
        link_reads = link_charge = 0;
        fail_link = fault == 1 ? 2 : 0;
        u32 word;
        CHECK(cf_fat_word(c, 0, &word) && word == 17);
        CHECK(link_reads == 1 && link_charge == 5 && c->fat_size == 4 && !c->saved);
        CHECK(cf_fat_word(c, 0, &word) && word == 17 && link_reads == 1 && c->saved == 5);
        for (unsigned i = 0; i < 28; ++i)
            CHECK(cf_charge(c, 0));
        unsigned start = boundary - 3;
        CHECK(cf_fat_word(c, start, &word) == (fault != 1));
        if (fault == 1) {
            CHECK(c->io && !c->fat_size && link_reads == 2);
            CHECK(cf_fat_word(c, start, &word) && word == 17 + start && link_reads == 3);
            continue;
        }
        CHECK(c->fat_size == 12 && link_reads == 2 && word == 17 + start);
        if (fault >= 2) {
            if (fault == 2)
                c->calls = 2048;
            else
                c->bytes = CfCredit - 4;
            CHECK(!cf_fat_word(c, start + 1, &word) && c->limit && link_reads == 2);
            continue;
        }
        for (unsigned i = start + 1; i < c->sectors; ++i) {
            CHECK(cf_fat_word(c, i, &word) && word == 17 + i);
            CHECK(c->saved + link_charge == c->bytes);
        }
        CHECK(link_reads == 3 && c->fat_size == 20 && c->calls == 38 && c->bytes == 78);
        CHECK(!cf_fat_word(c, c->sectors, &word) && link_reads == 3);
        c->fat[1] = c->sectors;
        CHECK(!cf_fat_word(c, boundary, &word) && link_reads == 3);
    }
}
// A 4032-byte mini stream. All 63 links are consumed in order. Check
// control bytes and data bytes separately, including a cycle in a hit.
static unsigned run_fault, run_links, run_words, run_data, run_spans;
static u32 run_fixture(void *arg, u32 off, u8 *out, u32 n) {
    CfbCursor *c = arg;
    if (off < 2 * c->sector) {
        CHECK(off >= c->sector && n && n <= 32 && !(n % 4));
        CHECK(off - c->sector == run_words * 4 && n / 4 <= 63 - run_words);
        run_links++;
        for (unsigned i = 0; i < n; i += 4) {
            ++run_words;
            dword(out + i, run_fault && run_words == 62 ? 1 : run_words == 63 ? CfbEnd : run_words);
        }
    } else {
        CHECK(off - 2 * c->sector == run_data && n <= 4032 - run_data);
        CHECK(n <= c->sector - off % c->sector);
        ++run_spans;
        for (unsigned i = 0; i < n; ++i)
            out[i] = (u8)++run_data;
    }
    return c->size;
}
static void mini_run(unsigned sector) {
    CfbCursor *c = &cursor;
    for (run_fault = 0; run_fault <= 1; ++run_fault) {
        memset(c, 0, sizeof *c);
        c->sector = sector;
        c->miniCount = 63;
        c->size = 10 * sector;
        c->fetch = run_fixture;
        c->arg = c;
        c->miniFat.used = c->miniFat.length = 1;
        c->miniStream.used = c->miniStream.length = (4032 + sector - 1) / sector;
        for (unsigned i = 0; i < c->miniStream.used; ++i)
            c->miniStream.ids[i] = i + 1;
        run_links = run_words = run_data = run_spans = 0;
        u8 output[4033];
        output[4032] = 99;
        CHECK(cf_read_mini(c, 0, output, 4032) == !run_fault);
        CHECK(output[4032] == 99 && !c->io && !c->limit);
        if (run_fault) {
            CHECK(run_words == 62 && run_links == 15 && run_data == (sector == 512 ? 3584 : 0));
            continue;
        }
        CHECK(run_words == 63 && run_links == 16 && run_data == 4032);
        CHECK(run_spans == (sector == 512 ? 8 : 1));
        CHECK(c->calls == 126 && c->bytes == 4410);
        CHECK(c->bytes == c->saved + run_links + 4 * run_words + run_data + run_spans);
        for (unsigned i = 0; i < run_data; ++i)
            CHECK(output[i] == (u8)(i + 1));
    }
}
static int verify_range(u8 *file) {
    u8 root[128];
    if (!cf_open(&cursor, range_fetch, file, root))
        return 0;
    for (unsigned i = 0; i < c.count; i++) {
        const CfbStream *s = c.stream + i;
        unsigned units = decode(s->name + 64, 2) / 2 - 1, size;
        u16 name[32];
        CHECK(units < 32);
        for (unsigned k = 0; k < units; k++)
            name[k] = decode(s->name + k * 2, 2);
        if (!cf_read(&cursor, name, units, result, sizeof(result), &size) || size != s->size)
            return 0;
        for (unsigned j = 0; j < size; j++)
            CHECK(result[j] == c.data[s->offset + j]);
    }
    unsigned unused;
    CHECK(!cf_read(&cursor, u"Missing", 7, result, sizeof(result), &unused) && cursor.missing);
    return 1;
}
static void sparse_media(void) {
    unsigned bytes = make(512);
    CHECK(cfb_read(&c, image, bytes));
    memcpy(prefix, image, bytes);
    enum { first = 6, difat = first + CfFats, last = CfSectors - 2 };
    extent = CfMax;
    dword(prefix + 44, CfFats);
    dword(prefix + 48, last);
    dword(prefix + 68, difat);
    dword(prefix + 72, 32);
    memset(prefix + 512 * (first + 1), 0xff, 512 * (CfFats + 32));
    u8 *fat = prefix + 512 * (first + 1);
    memcpy(fat, image + 512, 512);
    dword(fat, CfbFree);
    dword(fat + 4, CfbFree);
    dword(fat + last * 4, 2);
    for (unsigned i = 0; i < CfFats; i++) {
        // The inline 109 FAT slots are followed by 32 sectors with 127
        // FAT slots plus a next-sector pointer in each.
        u8 *slot = i < 109 ? prefix + 76 + 4 * i
                           : prefix + (1 + difat + (i - 109) / 127) * 512 + 4 * ((i - 109) % 127);
        dword(slot, first + i);
        dword(fat + 4 * (first + i), CfbFat);
    }
    for (unsigned i = 0; i < 32; i++) {
        dword(fat + 4 * (difat + i), CfDiFat);
        dword(prefix + (difat + 1 + i) * 512 + 508, i == 31 ? CfbEnd : difat + i + 1);
    }
    CHECK(verify_range(prefix) && cursor.bytes < 20000 && cursor.calls < 128);
    interruptAt = extent - 512;
    CHECK(!verify_range(prefix) && cursor.io);
    interruptAt = 0;
    dword(fat + 4 * (first + CfFats - 1), CfbFree);
    CHECK(!verify_range(prefix));
    dword(fat + 4 * (first + CfFats - 1), CfbFat);
    dword(fat + 4 * last, last);
    CHECK(!verify_range(prefix));
    dword(fat + 4 * last, 2);
    dword(fat + 4 * difat, CfbFree);
    CHECK(!verify_range(prefix));
    dword(fat + 4 * difat, CfDiFat);
    dword(prefix + (difat + 1) * 512 + 508, difat);
    CHECK(!verify_range(prefix));
    dword(prefix + (difat + 1) * 512 + 508, difat + 1);
    dword(prefix + 80, first);
    CHECK(!verify_range(prefix));
    dword(prefix + 80, first + 1);
    CHECK(verify_range(prefix));
    unsigned n;
    CHECK(!cf_read(&cursor, u"Z", 32, result, sizeof(result), &n));
    cursor.bytes = CfCredit;
    CHECK(!cf_get(&cursor, 0, result, 1) && cursor.limit);
}
// An all-black tree is allowed to be a linked list. Search 60 levels,
// then check that a backward edge is rejected before reaching the target.
static void skewed_tree(void) {
    make(512);
    memset(image + 512, 0xff, 512);
    memset(image + 1024, 0, 16 * 512);
    dword(image + 512, CfbFat);
    for (unsigned i = 1; i <= 16; ++i)
        dword(image + 512 + i * 4, i == 16 ? CfbEnd : i + 1);
    dword(image + 60, CfbEnd);
    dword(image + 64, 0);
    u8 *dir = image + 1024;
    directory(dir, u"Root Entry", CfbFree, CfbFree, CfbEnd, 0);
    dir[66] = 5;
    dword(dir + 76, 1);
    u16 name[2] = {0};
    for (unsigned i = 1; i <= 60; i++) {
        name[0] = 0x3040 + i;
        directory(dir + 128 * i, name, CfbFree, i == 60 ? CfbFree : i + 1, CfbEnd, 0);
    }
    extent = 18 * 512;
    u8 root[128];
    unsigned n;
    CHECK(cf_open(&cursor, range_fetch, image, root));
    CHECK(cf_read(&cursor, name, 1, result, sizeof(result), &n) && !n);
    dword(dir + 128 * 58 + 72, 23);
    CHECK(cf_open(&cursor, range_fetch, image, root));
    CHECK(!cf_read(&cursor, name, 1, result, sizeof(result), &n) && !cursor.limit);
}
static void western_strings(void) {
    MsiText t;
    const u8 word[] = {0xa9, ' ', 0xe9, 0xff};
    CHECK(!msi_decode_string(&db, word, sizeof(word), 0, &t));
    CHECK(msi_decode_string(&db, word, sizeof(word), 1252, &t));
    CHECK(msi_same(t, MSI_LITERAL("© éÿ")));
}
static MsiCatalog remote;
static unsigned stringReads, stringFail;
static u32 column_fetch(void *arg, u32 off, u8 *out, u32 n) {
    (void)arg;
    CfbCursor *c = &remote.cf;
    unsigned sector = c->sector;
    unsigned starts[] = {sector - 4, sector, sector + 8, sector + sizeof(remote.temp) + 4};
    unsigned sizes[] = {4, 5, 3, 3};
    CHECK(stringReads < 4 && off == sector + starts[stringReads] && n == sizes[stringReads]);
    if (++stringReads == stringFail)
        return 0;
    memcpy(out, prefix + off - sector, n);
    return c->size;
}
static void string_windows(void) {
    for (unsigned sector = 512; sector <= 4096; sector *= 8) {
        for (unsigned fault = 0; fault < 5; ++fault) {
            memset(&db, 0, sizeof db);
            memset(&remote, 0, sizeof remote);
            CfbCursor *c = &remote.cf;
            c->sector = sector;
            db.ids = 9;
            remote.page = UTF8;
            // Leave one hole between the two groups and another wider than
            // the decode buffer. Never read either. The middle ID spans sectors.
            for (unsigned id = 2; id <= 7; ++id)
                remote.offsets[id] = sector - 4 + 3 * (id - 2);
            remote.offsets[8] = sector + sizeof(remote.temp) + 4;
            remote.bytes = remote.offsets[9] = remote.offsets[8] + 3;
            memcpy(prefix + sector - 4, "abcDEFghiXXXklm", 15);
            memcpy(prefix + remote.offsets[8], "nop", 3);
            CfbChain *chain = &remote.strings;
            chain->used = chain->length = (remote.bytes + sector - 1) / sector;
            for (unsigned i = 0; i < chain->used; ++i)
                chain->ids[i] = i;
            c->size = (chain->used + 1) * sector;
            c->fetch = column_fetch;
            stringReads = 0;
            stringFail = fault == 1 ? 2 : 0;
            c->calls = 2048 - 6 + (fault == 2);
            c->bytes = CfCredit - 21 + (fault == 3);
            const u8 col[] = {4, 0, 2, 0, 2, 0, 0, 0, 6, 0, 3, 0, 8, 0};
            CHECK(msi_load_column(&remote, &db, col, 7, fault != 4) == !fault);
            CHECK(!!c->io == (fault == 1) && !!c->limit == (fault == 2 || fault == 3));
            if (fault) {
                CHECK(!db.strings[8].n);
                if (fault == 1 || fault == 4)
                    CHECK(!db.strings[4].n);
                continue;
            }
            CHECK(c->calls == 2048 && c->bytes == CfCredit && stringReads == 4);
            CHECK(msi_same(db.strings[2], MSI_LITERAL("abc")));
            CHECK(msi_same(db.strings[3], MSI_LITERAL("DEF")));
            CHECK(msi_same(db.strings[4], MSI_LITERAL("ghi")));
            CHECK(msi_same(db.strings[6], MSI_LITERAL("klm")));
            CHECK(msi_same(db.strings[8], MSI_LITERAL("nop")));
            CHECK(!db.strings[1].n && !db.strings[5].n && !db.strings[7].n);
            CHECK(db.strings[4].s < db.strings[2].s && db.strings[6].s < db.strings[3].s);
            CHECK(msi_load_column(&remote, &db, col, 7, 1) && stringReads == 4);
        }
    }
}
static int open_remote(void) {
    memset(&db, 0, sizeof db);
    memset(&remote, 0, sizeof remote);
    u8 root[128];
    return cf_open(&remote.cf, range_fetch, image, root) && msi_catalog_schema(&remote, &db);
}
static void remote_table(void) {
    unsigned size = make(512);
    CHECK(size == 3072);
    u8 *pool = image + 2560, *dir = image + 1024;
    u8 *data = dir + 128 * 5, *index = dir + 128 * 6;
    // Replace the short data stream with nine regular sectors. A skipped
    // long string pushes "Small" across the last sector boundary.
    unsigned head = decode(data + 120, 4) - 5;
    memcpy(image + 3072, pool + 64, head);
    memset(image + 3072 + head, 'x', 4094 - head);
    memcpy(image + 3072 + 4094, pool + 64 + head, 5);
    word(pool + 60, 4094 - head);
    word(pool + 64, 5);
    word(pool + 66, 1);
    word(pool + 384 + 18, 16);
    dword(index + 120, 68);
    dword(image + 2048, 1);
    dword(image + 2052, CfbEnd);
    dword(image + 2056, CfbFree);
    dword(data + 116, 5);
    dword(data + 120, 4099);
    for (unsigned i = 5; i <= 13; i++)
        dword(image + 512 + 4 * i, i == 13 ? CfbEnd : i + 1);
    extent = 15 * 512;
    CHECK(open_remote() && db.count == 2 && db.ids == 17 && !db.strings[16].n);
    MsiTable *t = msi_table(&db, MSI_LITERAL("Metric"));
    CHECK(t && !t->data && !msi_catalog_load(&remote, &db, t));
    CHECK(msi_same(db.strings[16], MSI_LITERAL("Small")) && !db.strings[15].n);
    CHECK(t->rows == 2 && t->keys == 1);
    unsigned reads = remote.cf.calls;
    CHECK(!msi_catalog_load(&remote, &db, t) && remote.cf.calls == reads);
    CHECK(msi_catalog_load(&remote, &db, 0) == 1628);
    dword(image + 512 + 4 * 13, 5); // cycle
    CHECK(!open_remote());
    dword(image + 512 + 4 * 13, CfbEnd);
    word(pool + 64, 6); // declared string overrun
    CHECK(!open_remote());
    word(pool + 64, 5);
    word(pool + 384 + 18, 17);
    CHECK(open_remote());
    t = msi_table(&db, MSI_LITERAL("Metric"));
    CHECK(msi_catalog_load(&remote, &db, t) == MsiInvalid && !t->data);
    reads = remote.cf.calls;
    CHECK(msi_catalog_load(&remote, &db, t) == MsiInvalid && remote.cf.calls == reads);
    word(pool + 384 + 18, 16);
    word(pool + 256 + 38, 0x9900);
    CHECK(open_remote());
    t = msi_table(&db, MSI_LITERAL("Property"));
    CHECK(msi_catalog_load(&remote, &db, t) == 50 && !t->data);
}
static void composite_keys(void) {
    unsigned n = fresh(512);
    u8 *data = db.file + 2560;
    // Metric(Name, Delta) has a nullable second key. (alpha, -23)
    // and (alpha, NULL) differ. Two copies of (alpha, NULL) conflict.
    word(data + 256 + 42, 0xb502);
    word(data + 384 + 2, 12);
    CHECK(!msi_parse_status(&db, n));
    MsiTable *t = msi_table(&db, MSI_LITERAL("Metric"));
    CHECK(t && t->keys == 2 && !msi_raw(t, 1, 1));
    word((u8 *)t->data + 4, 0);
    CHECK(!msi_valid_rows(&db, t));
    corrupt(2560 + 256 + 36, 2, 0xbd48); // no mandatory key part
}
