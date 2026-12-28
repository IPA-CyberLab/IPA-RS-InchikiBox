// Decode the complete on-disk file after all four guests have exited.
// An expected line must be followed by zero padding through its 16th unit.
static void verify_month(const Name *name, int january, const u16 *pair) {
    const MemoryFile *f = find_disk(name);
    CHECK(f && !f->directory && f->length == 3984);
    const u8 *p = f->bytes;
    CHECK(decode(p, 4) == 0x31444249 && decode(p + 4, 4) == (january ? 202701u : 202612u));
    CHECK(decode(p + 8, 4) == (pair ? 0u : january ? 1u : 3u) && !decode(p + 12, 4));
    p += 16;
    for (unsigned day = 1; day <= 31; day++)
        for (unsigned row = 0; row < 4; row++) {
            const u16 *text = u"";
            if (pair)
                text = day == 1 && !row ? pair : u"";
            else if (!january && day == 1 && !row)
                text = u"大掃除";
            else if (day == 1 && row == (january ? 0u : 1u))
                text = u"台所の片付け";
            else if (january && day == 2 && !row)
                text = u"書き初め";
            else if (!january && day == 4 && !row)
                text = u"買い物";
            for (unsigned j = 0; j < 16; j++, p += 2) {
                CHECK(decode(p, 2) == *text);
                if (*text)
                    text++;
            }
            CHECK(!*text);
        }
    CHECK(p == f->bytes + f->length);
}
static void verify_daybooks(const char *path, const u16 *pair) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(file_count == 2);
    verify_month(&(Name){u"１２月の手帳.dat"}, 0, pair);
    verify_month(&(Name){u"１月の手帳.dat"}, 1, pair);
}
