// Host-side oracle. Check the persisted file, independent of the two
// guests, including row orientation, file length and all BGR triples.
static void verify_bitmap(const Name *name, int editor, int cobalt) {
    const MemoryFile *file = find_disk(name);
    CHECK(file && !file->directory && file->length == 630);
    static const u8 header[54] = {66,        77,        118,      2,         [10] = 54, [14] = 40,
                                  [18] = 16, [22] = 12, [26] = 1, [28] = 24, [34] = 64, [35] = 2};
    for (unsigned i = 0; i < 54; i++)
        CHECK(file->bytes[i] == header[i]);
    const u32 rgb[] = {0xfffbef, 0x233752, 0x22655e, 0x77cbb4,
                       0xf5c65c, 0xdc5f48, 0xf6b49b, 0x6e94bd};
    static const char rows[12][17] = {"0040000000000000", "0055500000000000", "0055500001100000",
                                      "0055500010010000", "0000000100001000", "0000001770077100",
                                      "0000017777777710", "0022177777777771", "2222223333322222",
                                      "3333333333333333", "7777733377777333", "3333333333333333"};
    for (unsigned i = 0; i < 192; i++) {
        unsigned x = i % 16, y = 11 - i / 16, ink = 0;
        if (editor) {
            ink = rows[y][x] - '0';
            if (!y && x == 2 && cobalt)
                ink = 7;
            if (editor == 2 && !y && x == 1)
                ink = cobalt ? 6 : 3;
        } else if (!y) {
            if (!x)
                ink = 3;
            else if (x == 15)
                ink = 2;
        } else if (y == 11) {
            if (!x)
                ink = 4;
            else if (x == 15)
                ink = 5;
        } else if (x - y == 1)
            ink = 7;
        else if (x - y == 2)
            ink = 1;
        CHECK(ink < 8 && decode(file->bytes + 54 + 3 * i, 3) == rgb[ink]);
    }
}
static void verify_stamps(const char *path, int interactive_pair) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(file_count == (interactive_pair ? 2u : 1u));
    if (interactive_pair) {
        verify_bitmap(&(Name){u"東京店絵.bmp"}, 1, interactive_pair == 2);
        verify_bitmap(&(Name){u"大阪店絵.bmp"}, 2, interactive_pair == 2);
    } else
        verify_bitmap(&(Name){u"絵見本.bmp"}, 0, 0);
}
