// Inspect persisted bytes after both guests exit. The two sessions use
// identical registry and file names, and equal-length but different text.
static void ink_registration(Name path, const u16 *data, unsigned bytes) {
    unsigned key = find_key(&path);
    CHECK(key);
    RegistryValue *v = find_value(key, &(Name){0});
    CHECK(v && v->type == 1 && v->size == bytes);
    for (unsigned i = 0; i < bytes; i++)
        CHECK(v->data[i] == ((const u8 *)data)[i]);
}
static void verify_inkpad(const char *path, int west) {
    static const u16 east_text[] = u"駅前で十時に集合", west_text[] = u"会議は十時に変更";
    static const u16 app[] = u"Inchiki.Note.1";
    static const u16 command[] = u"\"C:\\Inchiki\\Note Pad.exe\" \"%1\"";
    _Static_assert(sizeof east_text == sizeof west_text, "same size");
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(file_count == 2 && disk_directory(&(Name){u"作業"}));
    note((Name){u"作業\\会議メモ.ibd"}, west ? west_text : east_text, sizeof east_text - 2);
    ink_registration((Name){u"Software\\Classes\\.ibd"}, app, sizeof app);
    ink_registration((Name){u"Software\\Classes\\Inchiki.Note.1\\shell\\open\\command"}, command,
                     sizeof command);
}
