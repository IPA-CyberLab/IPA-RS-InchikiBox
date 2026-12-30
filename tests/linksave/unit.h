// Exercise the wire operation independently from COM and path conversion.
static void no_initial_change(Message m, u32 error) {
    u64 identity = last_file_index;
    unsigned count = file_count, used = volume_used;
    int dirty = state_dirty;
    state_dirty = 0;
    object_request(1, &m);
    CHECK(m.value == ~0ul && m.error == error && !m.n);
    CHECK(!state_dirty && count == file_count && identity == last_file_index &&
          used == volume_used);
    state_dirty = dirty;
}
static void inline_files(void) {
    Message body = {.op = OpenDisk,
                    .c = CreateWithData | 2,
                    .a = InitialAccess,
                    .n = 8,
                    .data = {2, 0, 'q', 0, 0, '1', 0, 0xff}};
    Message m = body;
    m.value = 1;
    no_initial_change(m, 87);
    m = body;
    m.inherit = 1;
    no_initial_change(m, 87);
    m = body;
    m.a = 2;
    no_initial_change(m, 87);
    m = body;
    m.b = 1;
    no_initial_change(m, 87);
    m = body;
    m.c |= NativeOpen;
    no_initial_change(m, 87);
    m = body;
    m.n = FileBytes + 1;
    no_initial_change(m, 87);
    m.n = 4;
    no_initial_change(m, 87);
    m = body;
    m.data[0] = 6;
    no_initial_change(m, 123);
    m.data[0] = 3;
    no_initial_change(m, 123);
    m = body;
    m.data[2] = ':';
    no_initial_change(m, 123);
    unsigned cap = volume_capacity;
    volume_capacity = committed_except(0) + 3;
    no_initial_change(body, 112);
    volume_capacity++;
    m = body;
    object_request(0, &m);
    CHECK(!m.error && m.value != ~0ul);
    Handle *h = lookup(0, m.value);
    CHECK(h && h->file && h->cursor && h->cursor->offset == 4);
    MemoryFile *f = h->file;
    CHECK(f->length == 4 && decode(f->bytes, 4) == decode(body.data + 4, 4));
    u64 id = f->identity, version = f->revision;
    no_initial_change(body, 32);
    Message close = {.op = CloseObject, .value = m.value};
    object_request(0, &close);
    CHECK(close.value);
    m = body;
    m.n++;
    m.data[4] = 0xfe;
    no_initial_change(m, 112);
    CHECK(f->length == 4 && f->revision == version &&
          decode(f->bytes, 4) == decode(body.data + 4, 4));
    volume_capacity = cap;
    m = body;
    m.n = FileBytes;
    m.data[FileBytes - 1] = 0x83;
    object_request(1, &m);
    CHECK(m.value != ~0ul && m.error == 183 && f->identity == id);
    CHECK(f->length == FileBytes - 4 && f->bytes[FileBytes - 5] == 0x83 &&
          f->revision == version + 1);
    close = (Message){.op = CloseObject, .value = m.value};
    object_request(1, &close);
    CHECK(close.value);
    m = body;
    m.n = 5;
    object_request(0, &m);
    CHECK(m.value != ~0ul && m.error == 183 && f->identity == id);
    CHECK(f->length == 1 && !f->bytes[0] && f->revision == version + 2);
    release_all(0);
}
