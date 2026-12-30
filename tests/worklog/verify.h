// No guest header or parser is used for the reference export.
static void verify_worklog(const char *path) {
    static const u16 expected[] = u"\ufeff番号\t種類\t内容\r\n"
                                  u"1\t情報\t東京行きの準備\r\n"
                                  u"2\t注意\t雨のため予定を変更\r\n"
                                  u"3\t情報\t東京行きの準備完了\r\n"
                                  u"4\t異常\t強風で運休\r\n"
                                  u"5\t情報\tバスに乗車\r\n"
                                  u"6\t情報\t東京駅に到着\r\n";
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(file_count == 1);
    const MemoryFile *f = find_disk(&(Name){u"作業記録.tsv"});
    CHECK(f && !f->directory && f->length == sizeof expected - 2);
    for (unsigned i = 0; i < f->length; i += 2)
        CHECK(decode(f->bytes + i, 2) == expected[i / 2]);
}
