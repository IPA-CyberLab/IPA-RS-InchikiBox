// Compare the serialized slots byte-for-byte with an independent volume
// allocation. Deliberately allocate in the reverse of directory order.
static unsigned stored_size(unsigned i, int full) {
    if (i == 0)
        return 5;
    if (i == 1)
        return volume_capacity / 2;
    if (i == 2)
        return full ? volume_capacity / 2 - 5 : volume_capacity / 4;
    return 0;
}
static u8 stored_byte(unsigned i, unsigned pos) {
    return (u8)(pos * 7u + (pos >> 8) + i * 37u + 3);
}
static void verify_layout(int full) {
    CHECK(file_count == 4);
    CHECK(registry->keys[1].path.ch[0] == 'Q' && registry->keys[1].written == 123456789);
    unsigned total = 0;
    for (unsigned i = 0; i < file_count; i++) {
        const MemoryFile *f = files + i;
        CHECK(f->name.ch[0] == 'a' + i && !f->name.ch[1] && !f->directory);
        CHECK(f->length == stored_size(i, full));
        for (unsigned j = 0; j < f->length; j++)
            CHECK(f->bytes[j] == stored_byte(i, j));
        total += f->length;
    }
    CHECK(volume_used == total && (full ? (total == volume_capacity) : (total < volume_capacity)));
}
static void check_layout(const char *path, int shared, int writing) {
    static Registry keys;
    registry = &keys;
    CHECK(volume_capacity > BaseVolume && set_state_scope("fixture/layout"));
    state_open(path, 0);
    if (shared)
        use_state_storage();
    state_load();
    if (!writing) {
        CHECK(generation == 2 || generation == 3);
        verify_layout(generation == 3);
        return;
    }
    CHECK(!file_count && !volume_used && generation == 1);
    disk_now = 123456789;
    keys.keys[1] = (RegistryKey){.path = {u"Q"}, .written = disk_now};
    for (unsigned i = 0; i < 4; i++) {
        u16 name[] = {'a' + i, 0};
        Message m = at(0, OpenDisk, name);
        CHECK(!m.error && lookup(0, m.value));
    }
    release_all(0);
    for (unsigned i = 3; i--;) {
        MemoryFile *f = files + i;
        CHECK(resize_contents(f, stored_size(i, 0)));
        for (unsigned j = 0; j < f->length; j++)
            f->bytes[j] = stored_byte(i, j);
    }
    CHECK(files[2].bytes < files[1].bytes && files[1].bytes < files[0].bytes);
    for (int full = 0; full <= 1; full++) {
        if (full) {
            MemoryFile *f = files + 2;
            unsigned start = f->length;
            CHECK(resize_contents(f, stored_size(2, 1)));
            for (unsigned j = start; j < f->length; j++)
                f->bytes[j] = stored_byte(2, j);
        }
        state_dirty = 1;
        verify_layout(full);
        state_save();
        verify_layout(full);
        CHECK(!state_dirty && generation == 2u + full);
    }
}
