// Include invalid encodings and memory representations that FLD m80
// preserves. FXAM must neither normalize an operand nor force a stack read.
static void examine(Extended value, u16 classification) {
    one(0xe3db, 2);
    x87_push(value);
    u16 sign = value.high & 0x8000 ? X87C1 : 0;
    u16 full = sign | classification, empty = sign | 0x4100;
#ifdef __x86_64__
    u8 input[10];
    u16 before, a, b;
    ext_write(input, value);
    __asm__ volatile("fnstcw %[before]\nfninit\nfldt %[in]\nfxam\nfnstsw %[a]\n"
                     "ffree %%st(0)\nfxam\nfnstsw %[b]\nfninit\nfldcw %[before]"
                     : [before] "=&m"(before), [a] "=m"(a), [b] "=m"(b)
                     : [in] "m"(input)
                     : "memory");
    CHECK((a & 0x477f) == full);
    CHECK((b & 0x477f) == empty);
#endif
    fpu.status |= 0x4700 | FpOverflow;
    one(0xe5d9, 2);
    CHECK(fpu.status == (0x3800 | FpOverflow | full) && fpu.occupied == 0x80);
    Extended x = x87_read(7);
    CHECK(x.high == value.high && x.sig == value.sig);
    one(0xc0dd, 2); // FFREE ST(0)
    one(0xe5d9, 2);
    CHECK(fpu.status == (0x3800 | FpOverflow | empty) && !fpu.occupied);
}
static void test_examine(void) {
    static const struct {
        Extended number;
        u16 classification;
    } cases[] = {
        {{0, 0}, 0x4000},
        {{1, 0}, 0x4400},
        {{EXT_INTEGER - 1, 0}, 0x4400},
        {{EXT_INTEGER, 0}, 0x4400},
        {{EXT_INTEGER, 1}, 0x400},
        {{EXT_INTEGER, ExtBias}, 0x400},
        {{~0ul, ExtInf - 1}, 0x400},
        {{EXT_INTEGER, ExtInf}, 0x500},
        {{EXT_INTEGER | 3, ExtInf}, 0x100},
        {{EXT_INTEGER | EXT_QUIET, ExtInf}, 0x100},
        {{0, ExtInf}, 0},
        {{EXT_QUIET, ExtInf}, 0},
        {{1, 1}, 0},
        {{0, ExtBias}, 0},
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        Extended x = cases[i].number;
        examine(x, cases[i].classification);
        x.high |= 0x8000;
        examine(x, cases[i].classification);
    }
    one(0xe3db, 2);
}
#ifdef __x86_64__
static void compare_constants(u16 cw, const Extended *values) {
    u8 stored[7][10];
    u16 status[7], before;
    __asm__ volatile("fnstcw %[orig]\nfninit\nfldcw %[cw]\n"
                     "fld1\nfnstsw 0(%[sw])\nfstpt 0(%[out])\n"
                     "fldl2t\nfnstsw 2(%[sw])\nfstpt 10(%[out])\n"
                     "fldl2e\nfnstsw 4(%[sw])\nfstpt 20(%[out])\n"
                     "fldpi\nfnstsw 6(%[sw])\nfstpt 30(%[out])\n"
                     "fldlg2\nfnstsw 8(%[sw])\nfstpt 40(%[out])\n"
                     "fldln2\nfnstsw 10(%[sw])\nfstpt 50(%[out])\n"
                     "fldz\nfnstsw 12(%[sw])\nfstpt 60(%[out])\nfldcw %[orig]"
                     : [orig] "=&m"(before)
                     : [cw] "m"(cw), [sw] "r"(status), [out] "r"(stored)
                     : "memory");
    for (unsigned i = 0; i < 7; ++i) {
        Extended native = ext_read(stored[i]);
        CHECK(!(status[i] & 0x27f));
        CHECK(native.high == values[i].high && native.sig == values[i].sig);
    }
}
#endif
static void test_constants(void) {
    // The nearest representations are identical at all PC settings.
    static const Extended nearest[] = {
        {EXT_INTEGER, 0x3fff},
        {0xd49a784bcd1b8afeul, 0x4000},
        {0xb8aa3b295c17f0bcul, 0x3fff},
        {0xc90fdaa22168c235ul, 0x4000},
        {0x9a209a84fbcff799ul, 0x3ffd},
        {0xb17217f7d1cf79acul, 0x3ffe},
        {0},
    };
    for (unsigned mode = 0; mode < 4; ++mode) {
        for (unsigned pc = 0; pc < 4; ++pc) {
            if (pc == 1)
                continue;
            one(0xe3db, 2);
            fpu.control = 0x7f | (mode << 10) | (pc << 8);
            Extended loaded[7];
            for (unsigned i = 0; i < 7; ++i) {
                fpu.status |= X87C1;
                one(0xe8d9 + (i << 8), 2);
                CHECK(x87_top() == 7 - i && !(fpu.status & 0x27f));
                loaded[i] = x87_read(7 - i);
                Extended ref = nearest[i];
                if (mode == RoundUp && i == 1)
                    ref.sig++;
                if ((mode == RoundDown || mode == TowardZero) && i >= 2 && i <= 5)
                    ref.sig--;
                CHECK(loaded[i].sig == ref.sig && loaded[i].high == ref.high);
            }
#ifdef __x86_64__
            compare_constants(fpu.control, loaded);
#endif
            one(0xebd9, 2);
            one(0xecd9, 2);
            CHECK(fpu.occupied == 255 && x87_top() == 7 && (fpu.status & 0x27f) == 0x241);
            CHECK(x87_read(7).sig == ext_indefinite.sig && x87_read(7).high == ext_indefinite.high);
        }
    }
    one(0xe3db, 2);
}
