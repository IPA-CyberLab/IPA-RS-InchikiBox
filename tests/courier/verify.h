// Decode every byte independently of the guest's C representation.
static void verify_notice(const Name *path, int tokyo, int later, int alternate) {
    const MemoryFile *f = find_disk(path);
    CHECK(f && !f->directory && f->length == 148);
    const u8 *p = f->bytes;
    CHECK(decode(p, 4) == 0x31425249);
    CHECK(decode(p + 4, 4) == 1u + (later && tokyo));
    CHECK(decode(p + 8, 4) == 1u + (later && !tokyo));
    CHECK(decode(p + 12, 4) == 1 && decode(p + 16, 4) == 1);
    const u16 *letter = later       ? u"了解しました"
                        : alternate ? u"本日の棚卸し予定"
                                    : u"明日の打ち合わせ";
    const u16 *reply = alternate ? u"午後三時です" : u"午前十時です";
    for (unsigned i = 0; i < 3; i++) {
        const u16 *text = tokyo == (i != 2) ? letter : reply;
        for (unsigned j = 0; j <= 20; j++) {
            CHECK(decode(p + 20 + i * 42 + j * 2, 2) == *text);
            if (*text)
                text++;
        }
        CHECK(!*text);
    }
    CHECK(!decode(p + 146, 2));
}
static void verify_notices(const char *path, int phase) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(file_count == 2);
    verify_notice(&(Name){u"東京店回覧.bin"}, 1, phase == 1, phase == 2);
    verify_notice(&(Name){u"大阪店回覧.bin"}, 0, phase == 1, phase == 2);
}
