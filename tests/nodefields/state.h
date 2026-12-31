// Inspect the on-disk bytes from a two-property session with no files or
// registry edits. For negative fixtures keep the generation and CRC valid.
static void verify_node_record(const char *path, unsigned mode, unsigned value) {
    static Registry keys;
    static const u16 expected[] = u"仮想装置の状態";
    static const u8 marker[8] = {'I', 'B', 'P', 'N', 'P', 0, 0, 1};
    static const u8 format[16] = {0x68, 0xc6, 0x09, 0xf8, 0xa1, 0x5f, 0x32, 0x4d,
                                  0xbe, 0xd4, 0x8e, 0xe7, 0x22, 0xcb, 0x59, 0x27};
    registry = &keys;
    state_open(path, 0);
    state_load();
    CHECK(state_scope[0] && !file_count && !decode(snapshot + 28, 4));
    u8 *p = snapshot + state_prefix();
    if (!mode) {
        CHECK(!keys.node.count && field_bytes_equal(p, id_marker, 8));
        return;
    }
    CHECK(keys.node.count == 2 && field_bytes_equal(p, marker, 8));
    const unsigned size = 32 + 28 + sizeof expected;
    CHECK(decode(p + 8, 4) == size && field_bytes_equal(p + 12 + size, id_marker, 8));
    u8 *number = p + 12, *title = number + 32;
    CHECK(field_bytes_equal(number, format, 16) && decode(number + 16, 4) == 5 &&
          decode(number + 20, 4) == 7 && decode(number + 24, 4) == 4 &&
          decode(number + 28, 4) == value);
    CHECK(field_bytes_equal(title, format, 16) && decode(title + 16, 4) == 2 &&
          decode(title + 20, 4) == 18 && decode(title + 24, 4) == sizeof expected);
    for (unsigned i = 0; i < sizeof expected; i += 2)
        CHECK(decode(title + 28 + i, 2) == expected[i / 2]);
    if (mode == 1)
        return;
    if (mode == 2)
        p[7] = 2;
    else if (mode == 3)
        encode(p + 8, 4, size - 1);
    else if (mode == 4)
        encode(title + 16, 4, 5);
    else if (mode == 5)
        memcpy(number, device_namespace.data, 16);
    else if (mode == 6)
        title[28 + sizeof expected - 2] = 1;
    else
        CHECK(0);
    unsigned used = decode(snapshot + 16, 4);
    encode(snapshot + 20, 4, state_crc(snapshot, used));
    state_io(Pwrite, snapshot, used, ((generation - 1) & 1) * SlotBytes);
}
