// Read the persistent volume independently, including the UTF-16LE BOM
// and exact end of each file. Neither a temporary nor a duplicate may remain.
static void verify_shelf(const char *path, unsigned phase) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(file_count == (phase ? 4 : 3));
    const MemoryFile *root = find_disk(&(Name){u"共有書庫"});
    const MemoryFile *archive = find_disk(&(Name){u"共有書庫\\保管"});
    CHECK(root && root->directory && archive && archive->directory);
    Name main = {u"共有書庫\\文-予定.txt"};
    if (!phase) {
        note(main, u"\ufeff来週の会議", sizeof u"\ufeff来週の会議" - 2);
        return;
    }
    Name reply = {u"共有書庫\\保管\\文-返信.txt"};
    if (phase == 2)
        reply = (Name){u"共有書庫\\文-返信.txt"};
    if (phase == 3) {
        note(main, u"\ufeff午前九時から", sizeof u"\ufeff午前九時から" - 2);
        note(reply, u"\ufeff午後四時から", sizeof u"\ufeff午後四時から" - 2);
    } else {
        note(main, u"\ufeff午前十時から", sizeof u"\ufeff午前十時から" - 2);
        note(reply, u"\ufeff午後三時から", sizeof u"\ufeff午後三時から" - 2);
    }
}
