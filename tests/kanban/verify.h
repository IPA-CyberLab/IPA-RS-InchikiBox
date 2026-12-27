// Decode the saved HKCU value independently of the PE's C structures.
// Include the zero padding after the label and every vacated slot.
static void verify_board(const char *path, unsigned phase, int other) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(!file_count);
    unsigned key = find_key(&(Name){u"Software\\InchikiBox\\仕事の流れ"});
    CHECK(key);
    const RegistryValue *value = find_value(key, &(Name){u"カード一覧"});
    CHECK(value && value->type == 3 && value->size == 472);
    const u8 *p = value->data;
    CHECK(decode(p, 4) == 0x31424b49 && decode(p + 4, 4) == (phase == 2 ? 2 : 5));
    static const u16 *const labels[] = {u"", u"伝票の確認", u"書類の整理", u"東京店へ連絡",
                                        u"荷物の計量"};
    static const u16 *const alternate[] = {u"", u"請求の確認", u"写真の整理", u"大阪店へ連絡",
                                           u"在庫の点検"};
    static const u8 expected[][4][4] = {
        {{2}, {3}, {4}, {1}}, {{2, 3}, {0}, {0}, {1}}, {{0}, {0}, {1}, {0}}};
    for (unsigned col = 0; col < 4; col++) {
        const u8 *column = p + 8 + 116 * col;
        unsigned count = 0;
        for (unsigned j = 0; j < 4; j++) {
            const u8 *card = column + 4 + 28 * j;
            unsigned id = expected[phase][col][j];
            count += id != 0;
            CHECK(decode(card, 4) == id);
            CHECK(decode(card + 4, 4) == (phase != 2 && (id == 1 || (phase && id == 3))));
            const u16 *label = (phase == 2 && id) ? u"文" : other ? alternate[id] : labels[id];
            for (unsigned k = 0; k < 10; k++) {
                CHECK(decode(card + 8 + 2 * k, 2) == *label);
                if (*label)
                    label++;
            }
            CHECK(!*label);
        }
        CHECK(decode(column, 4) == count);
    }
}
