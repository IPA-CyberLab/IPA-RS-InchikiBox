// A 1024-byte file, one data section, no entry point and no executable code.
// The same directory is exercised by the host parser and a Win64 client.
static void put16(unsigned char *p, unsigned value) {
    p[0] = value;
    p[1] = value >> 8;
}
static void put32(unsigned char *p, unsigned value) {
    put16(p, value);
    put16(p + 2, value >> 16);
}
static void label(unsigned char *p, const char *name) {
    for (unsigned i = 0; name[i]; ++i)
        put16(p + i * 2, name[i]);
}
static void fixed_info(unsigned char *p, unsigned language, unsigned major) {
    put16(p, 160);
    put16(p + 2, 52);
    label(p + 6, "VS_VERSION_INFO");
    put32(p + 40, 0xfeef04bd);
    put32(p + 44, 0x10000);
    put32(p + 48, (major << 16) + 4);
    put32(p + 52, 0x00030002);
    put32(p + 56, 0x00060000);
    put32(p + 64, 0x3f);
    put32(p + 72, 0x40004);
    put32(p + 76, 2);
    put16(p + 92, 68);
    put16(p + 96, 1);
    label(p + 98, "VarFileInfo");
    put16(p + 124, 36);
    put16(p + 126, 4);
    label(p + 130, "Translation");
    put16(p + 156, language);
    put16(p + 158, 1200);
}
static void volume_image(unsigned char *p, unsigned machine, unsigned lang, unsigned major,
                         int two) {
    for (unsigned i = 0; i < 1024; ++i)
        p[i] = 0;
    put16(p, 0x5a4d);
    put32(p + 60, 64);
    unsigned char *h = p + 64;
    int plus = machine != 0x14c;
    put32(h, 0x4550);
    put16(h + 4, machine);
    put16(h + 6, 1);
    put16(h + 20, plus ? 240 : 224);
    put16(h + 22, plus ? 0x2022 : 0x2102);
    put16(h + 24, plus ? 0x20b : 0x10b);
    put32(h + 32, 512);
    put32(h + (plus ? 48 : 52), 0x10000000);
    put32(h + 56, 4096);
    put32(h + 60, 512);
    put16(h + 64, 6);
    put16(h + 72, 6);
    put32(h + 80, 8192);
    put32(h + 84, 512);
    put16(h + 92, 3);
    unsigned char *dirs = h + (plus ? 136 : 120);
    put32(dirs - 4, 16);
    put32(dirs + 16, 4096);
    put32(dirs + 20, two ? 432 : 272);
    unsigned char *s = dirs + 128;
    s[0] = '.';
    s[1] = 'r';
    s[2] = 's';
    s[3] = 'r';
    s[4] = 'c';
    put32(s + 8, 512);
    put32(s + 12, 4096);
    put32(s + 16, 512);
    put32(s + 20, 512);
    put32(s + 36, 0x40000040);
    unsigned char *r = p + 512;
    put16(r + 14, 1);
    put32(r + 16, 16);
    put32(r + 20, 0x80000018);
    put16(r + 38, 1);
    put32(r + 40, 1);
    put32(r + 44, 0x80000030);
    put16(r + 62, two ? 2 : 1);
    put32(r + 64, lang);
    put32(r + 68, 80);
    put32(r + 80, 4096 + 112);
    put32(r + 84, 160);
    fixed_info(r + 112, lang, major);
    if (two) {
        put32(r + 72, 0x411);
        put32(r + 76, 96);
        put32(r + 96, 4096 + 272);
        put32(r + 100, 160);
        fixed_info(r + 272, 0x411, major + 1);
    }
}
