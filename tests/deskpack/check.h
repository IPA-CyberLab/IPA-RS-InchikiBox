// Read the durable snapshot independently of setup, using the host's own
// file enumeration. 'pN' exports one exact file. 'xN' mutates its last byte
// and writes a new valid snapshot to exercise the separate approval gate.
static void deskpack(const char *mode, const char *path) {
    static const Name dirs[] = {{u"仕事の流れ"}, {u"窓順"}, {u"四人組"}, {u"部品64"}, {u"部品ARM"}};
    static const Name entries[] = {{u"仕事の流れ\\x86_64.exe"}, {u"仕事の流れ\\aarch64.exe"},
                                   {u"窓順\\x86_64.exe"},       {u"窓順\\aarch64.exe"},
                                   {u"四人組\\x86_64.exe"},     {u"四人組\\aarch64.exe"},
                                   {u"部品64\\client.exe"},     {u"部品64\\ibhelper.dll"},
                                   {u"部品ARM\\client.exe"},    {u"部品ARM\\ibhelper.dll"}};
    unsigned index = mode[1] - '0';
    CHECK(index < 10 && !mode[2]);
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(file_count == 15);
    for (unsigned i = 0; i < 5; ++i)
        CHECK(disk_directory(dirs + i));
    MemoryFile *f = find_disk(entries + index);
    CHECK(f && !f->directory && f->length);
    if (*mode == 'p') {
        CHECK(exact(Write, 1, f->bytes, f->length));
        return;
    }
    f->bytes[f->length - 1] ^= 1;
    state_dirty = 1;
    state_save();
}

// Reserve one entry for a pre-existing document. The complete installer
// fits with 14848 document bytes. One extra byte forces the last DLL write
// to fail, after the preceding nine files have already been created.
static void deskpack_space(const char *path, unsigned action) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    const u16 *name = u"預かり.txt";
    unsigned n = VolumeBytes - 50688 + (action & 1);
    if (action < 2) {
        CHECK(file_count == 0);
        disk_now = 133433000000000000ul;
        Message m = at(0, OpenDisk, name);
        CHECK(m.value && !m.error);
        MemoryFile *f = lookup(0, m.value)->file;
        CHECK(resize_contents(f, n));
        for (unsigned i = 0; i < n; i++)
            f->bytes[i] = (u8)(i * 31 + 7);
        state_save();
        return;
    }
    CHECK(file_count == 1 && last_file_index > 14);
    MemoryFile *f = find_disk(&(Name){u"預かり.txt"});
    CHECK(f && f->length == n && f->identity == 1 && !f->directory);
    for (unsigned i = 0; i < n; i++)
        CHECK(f->bytes[i] == (u8)(i * 31 + 7));
}
