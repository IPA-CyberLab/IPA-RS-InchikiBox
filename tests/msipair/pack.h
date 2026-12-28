// Place the last DLL in a regular FAT chain after the mini stream.
// Sector zero is the initial FAT. Add exactly enough overflow FAT
// sectors and describe them in the header's DIFAT.
static unsigned action_pack(Stream *s, unsigned start) {
    static u8 input[4 * 1024 * 1024];
    unsigned n = 0;
    for (;;) {
        REQUIRE(n < sizeof(input));
        long got = call(Read, 0, input + n, sizeof(input) - n);
        REQUIRE(got >= 0);
        if (!got)
            break;
        n += got;
    }
#ifdef GUARDED_ACTION
    REQUIRE(n == 5120 && start < 128);
#elif defined(SERVICE_CHECK) || defined(TENANT_ACTION)
    REQUIRE(n >= 4096 && !(n % Sector) && start < 128);
#else
    REQUIRE(n > 3 * 1024 * 1024 && !(n % Sector) && start < 128);
#endif
    unsigned blocks = n / Sector;
    unsigned fats = 1;
    while (fats * 128 < start + fats - 1 + blocks)
        fats++;
    unsigned first = start + fats - 1, end = first + blocks;
    REQUIRE(fats <= 109 && first < 128 && (end + 1) * Sector <= sizeof(file));
    encode(file + 44, 4, fats);
    u8 *extra = file + Sector * (start + 1);
    memset(extra, 0xff, Sector * (fats - 1));
    for (unsigned i = 1; i < fats; i++) {
        unsigned at = start + i - 1;
        encode(file + 76 + 4 * i, 4, at);
        encode(file + Sector + 4 * at, 4, ~2u);
    }
    for (unsigned i = first; i < end; i++) {
        u8 *word = i < 128 ? file + Sector + i * 4 : extra + (i - 128) * 4;
        encode(word, 4, i + 1 == end ? ~1u : i + 1);
    }
    s->start = first;
    s->size = n;
    memcpy(file + Sector * (first + 1), input, n);
    return end;
}
