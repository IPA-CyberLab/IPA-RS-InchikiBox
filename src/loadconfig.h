// One getrandom call per worker after fork, before syscall filtering.
// Keep the Win32 pointer mask and every module's cookie independent.
static struct {
    u64 pointer;
    u64 cookie[1 + LibraryLimit];
} process_random;

static void config_disjoint(Module *m, u64 offset, unsigned n, unsigned except) {
    for (unsigned i = 0; i < 16; i++) {
        if (i == except || !m->size[i])
            continue;
        if (offset < m->dir[i] + m->size[i] && m->dir[i] < offset + n)
            fail("load configuration overlap", i);
    }
}
static void seed_image_cookie(Module *m, unsigned index, u64 address) {
    u64 offset = address - m->va;
    if (offset >= m->extent || m->extent - offset < 8 || address % 8 ||
        image_mode(m, offset / Page) != (R | W))
        fail("security cookie placement", offset);
    config_disjoint(m, offset, 8, 16);
    u8 *target = image_table(m, offset, 8);
    if (decode(target, 8))
        fail("unsupported cookie initializer", index);
    u64 seed = process_random.cookie[index];
    if (!seed)
        fail("missing worker entropy", index);
    process_random.cookie[index] = 0;
    encode(target, 8, seed);
}
static void load_config(Module *m, unsigned index, unsigned characteristics, u64 sections,
                        unsigned count) {
    u64 offset = m->dir[10], n = m->size[10];
    if (characteristics & 0x4000)
        fail("unsupported Guard CF policy", offset);
    if (!n)
        return;
    // PE32+ only. Never infer the layout of an unknown version.
    if (n != 320 || offset % 8)
        fail("load configuration layout", n);
    immutable_payload(sections, count, offset, n, 1);
    config_disjoint(m, offset, n, 10);
    const u8 *config = image_table(m, offset, n);
    if (decode(config, 4) != n)
        fail("load configuration size", n);
    // TimeDateStamp and the two version numbers do not change policy.
    // Accept only a security cookie or the explicit UNUSED declaration.
    for (unsigned i = 12; i < n; i++)
        if (config[i] && !(i >= 88 && i < 96) && !(i >= 144 && i < 148))
            fail("unsupported load configuration field", i);
    u64 cookie = decode(config + 88, 8);
    u32 flags = decode(config + 144, 4);
    if (flags == 0x800 && !cookie)
        return;
    if (flags || !cookie)
        fail("unsupported load configuration flags", flags);
    seed_image_cookie(m, index, cookie);
}
