// Exercise the same broker bounds for either guest ISA. No worker-supplied
// lengths or names can overwrite another entry or erase registered formats.
static void clipboard_storage(void) {
    Message m = {.op = ClipOpen, .a = 1};
    CHECK(clip_request(1, &m) == 1400);
    m.b = 0x10003;
    CHECK(!clip_request(1, &m) && clip.window == m.b);
    CHECK(!clip_request(1, &m));
    m.c = 1;
    CHECK(clip_request(1, &m) == 5);
    m.c = ThreadLimit;
    CHECK(clip_request(1, &m) == 87);
    m.c = 0;
    m.view = 1;
    CHECK(clip_request(1, &m) == 5 && !clip.child);
    m.view = ClipChildSlots + 1;
    CHECK(clip_request(1, &m) == 87 && !clip.child);
    m.view = 0;
    m.b++;
    CHECK(clip_request(1, &m) == 5);
    m.b--;
    m.op = ClipEmpty;
    CHECK(!clip_request(1, &m) && clip.owner_window == m.b);
    unsigned serial = clip.sequence;
    for (unsigned i = 0; i < AtomSlots; i++) {
        m = (Message){
            .op = ClipFormatName, .a = AtomAdd, .n = 4, .data = {'X', 0, (i + 1) * 2, 0x4e}};
        CHECK(!clip_request(0, &m) && m.value == AtomFirst + i);
    }
    m = (Message){.op = ClipFormatName, .a = AtomAdd, .n = 2, .data = {'Z'}};
    CHECK(clip_request(0, &m) == 8);
    m = (Message){.op = ClipFormatName, .a = AtomAdd, .n = 4, .data = {'x', 0, 2, 0x4e}};
    CHECK(!clip_request(1, &m) && m.value == AtomFirst);
    m = (Message){.op = ClipFormatName, .a = AtomErase, .b = AtomFirst};
    CHECK(clip_request(1, &m) == 87);
    m.a = AtomRead;
    CHECK(!clip_request(1, &m) && m.n == 4 && m.data[0] == 'X');
    m = (Message){.op = SessionAtom, .a = AtomFind, .n = 4, .data = {'X', 0, 2, 0x4e}};
    CHECK(atom_operation(&m) == 2);
    m = (Message){.op = ClipPut, .b = AtomFirst + AtomSlots, .n = 1};
    CHECK(clip_request(1, &m) == 50);
    m = (Message){.op = ClipPut, .b = UnicodeText, .n = 3};
    CHECK(clip_request(1, &m) == 87);
    m = (Message){.op = ClipPut, .b = ClipAnsi, .n = 3, .data = {'a', 0, 'b'}};
    CHECK(clip_request(1, &m) == 87);
    m = (Message){.op = ClipPut, .b = ClipLocale, .n = 4, .data = {9, 4}};
    CHECK(clip_request(1, &m) == 50);
    m = (Message){.op = ClipPut, .b = AtomFirst, .n = FileBytes + 1};
    CHECK(clip_request(1, &m) == 87 && !clip.stored && clip.sequence == serial);
    for (unsigned i = 0; i < ClipSlots; i++) {
        m = (Message){.op = ClipPut, .b = AtomFirst + i, .n = FileBytes, .data = {i + 1}};
        m.data[FileBytes - 1] = 0xff;
        CHECK(!clip_request(1, &m));
    }
    m = (Message){.op = ClipPut, .b = AtomFirst + ClipSlots, .n = 1};
    CHECK(clip_request(1, &m) == 8 && clip.sequence == serial + ClipSlots);
    m = (Message){.op = ClipPut, .b = AtomFirst, .n = 3, .data = {9, 0, 8}};
    CHECK(!clip_request(1, &m) && clip.count == ClipSlots);
    m = (Message){.op = ClipRead, .b = AtomFirst, .n = 2};
    CHECK(clip_request(1, &m) == 122 && m.a == 3 && !m.n && !m.value);
    m.n = FileBytes;
    CHECK(clip_request(0, &m) == ClipboardNotOpen);
    m = (Message){.op = ClipWindowGone, .b = 0x10002};
    CHECK(!clip_request(1, &m) && clip.owner && clip.open);
    m.b++;
    CHECK(!clip_request(1, &m) && !clip.owner && !clip.open);
    m = (Message){.op = ClipOpen};
    CHECK(!clip_request(0, &m));
    m = (Message){.op = ClipRead, .b = AtomFirst, .n = FileBytes};
    CHECK(!clip_request(0, &m) && m.value && m.n == 3 && m.data[0] == 9 && m.data[2] == 8);
    m = (Message){.op = ClipRead, .b = AtomFirst + 1, .n = FileBytes};
    CHECK(!clip_request(0, &m) && m.n == FileBytes && m.data[0] == 2 && m.data[m.n - 1] == 0xff);
    m = (Message){.op = ClipEmpty};
    CHECK(!clip_request(0, &m));
    m = (Message){.op = ClipRead, .b = AtomFirst, .n = FileBytes};
    CHECK(!clip_request(0, &m) && !m.n && !m.value);
    clip_release(0);
}
