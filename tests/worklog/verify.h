// No guest header or parser is used for the reference export.
static void check_worklog(const char *path, const u16 *expected, unsigned bytes) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(file_count == 1);
    const MemoryFile *f = find_disk(&(Name){u"作業記録.tsv"});
    CHECK(f && !f->directory && f->length == bytes);
    for (unsigned i = 0; i < f->length; i += 2)
        CHECK(decode(f->bytes + i, 2) == expected[i / 2]);
}
static void verify_worklog(const char *path) {
    static const u16 expected[] = u"\ufeff番号\t種類\t内容\r\n"
                                  u"1\t情報\t東京行きの準備\r\n"
                                  u"2\t注意\t雨のため予定を変更\r\n"
                                  u"3\t情報\t東京行きの準備完了\r\n"
                                  u"4\t異常\t強風で運休\r\n"
                                  u"5\t情報\tバスに乗車\r\n"
                                  u"6\t情報\t東京駅に到着\r\n";
    check_worklog(path, expected, sizeof expected - 2);
}
// 32 submissions alternate by session. Only records 17..32 survive.
// Check every UTF-16 unit in the saved snapshot, including line endings.
static void verify_timed_log(const char *path, unsigned west) {
    static const u16 types[][3] = {u"情報", u"注意", u"異常"};
    static const u16 text[][9] = {u"東京行きの準備中", u"雨のため予定変更"};
    static const u16 header[] = u"\ufeff番号\t種類\t内容\r\n";
    u16 expected[sizeof header / 2 - 1 + 16 * 16];
    unsigned n = 0;
    for (unsigned i = 0; i < sizeof header / 2 - 1; ++i)
        expected[n++] = header[i];
    for (unsigned id = 17; id <= 32; ++id) {
        expected[n++] = '0' + id / 10;
        expected[n++] = '0' + id % 10;
        expected[n++] = '\t';
        expected[n++] = types[id % 3][0];
        expected[n++] = types[id % 3][1];
        expected[n++] = '\t';
        for (unsigned k = 0; k < 8; ++k)
            expected[n++] = text[((id - 1) ^ west) & 1][k];
        expected[n++] = '\r';
        expected[n++] = '\n';
    }
    CHECK(n * 2 == sizeof expected);
    check_worklog(path, expected, sizeof expected);
}
