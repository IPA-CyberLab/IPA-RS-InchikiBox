// Each ISA must produce the same guest x87 bits even if no physical x87 is
// available. Only this test can additionally compare with physical x64.
static void extended_oracle(u64 x, u16 cw) {
    fpu.control = cw;
    fpu.status = 0;
    Extended value = ext_float(8, x);
    u16 load_flags = fpu.status;
    u32 single_bits = ext_to_float(value, 4);
    u16 single_flags = fpu.status;
    fpu.status = load_flags;
    u64 integer = ext_to_integer(value, 8, 0);
    u16 integer_flags = fpu.status;
    fpu.status = 0;
    u64 double_bits = ext_to_float(ext_integer(8, x), 8);
    u16 double_flags = fpu.status;
#ifdef __x86_64__
    u16 before, sf, i_f, df;
    u32 s;
    u64 i, d;
    __asm__ volatile("fnstcw %[before]\nfninit\nfldcw %[cw]\n"
                     "fldl %[x]\nfstps %[s]\nfnstsw %[sf]\nfnclex\n"
                     "fldl %[x]\nfistpq %[i]\nfnstsw %[istatus]\nfnclex\n"
                     "fildq %[x]\nfstpl %[d]\nfnstsw %[df]\nfnclex\nfldcw %[before]"
                     : [before] "=&m"(before), [s] "=m"(s), [sf] "=m"(sf), [i] "=m"(i),
                       [istatus] "=m"(i_f), [d] "=m"(d), [df] "=m"(df)
                     : [cw] "m"(cw), [x] "m"(x)
                     : "memory");
    CHECK(single_bits == s);
    CHECK(single_flags == (sf & 0x23f));
    CHECK(integer == i);
    CHECK(integer_flags == (i_f & 0x23f));
    CHECK(double_bits == d);
    CHECK(double_flags == (df & 0x23f));
#else
    (void)single_bits;
    (void)single_flags;
    (void)integer;
    (void)integer_flags;
    (void)double_bits;
    (void)double_flags;
#endif
    // Unrounded binary64 and signed integer values both fit in 80 bits.
    u64 back = ext_to_float(value, 8);
    CHECK(back == x || ((x & binary64.inf) == binary64.inf && back == (x | binary64.quiet)));
    CHECK(ext_to_integer(ext_integer(8, x), 8, 0) == x);
}
static void test_extended(void) {
    arm = 0;
    reg[0] = STACK;
    one(0xe3db, 2);
    set_mxcsr(0xffc1); // DAZ, FTZ and SSE rounding must not affect x87.
    save(STACK, 8, 0xc004000000000000ul);
    one(0x00dd, 2); // FLD -2.5
    CHECK(x87_top() == 7 && fpu.occupied == 0x80 && x87_read(7).high == 0xc000);
    CHECK(fpu.ip == exe.va && fpu.data == STACK && fpu.opcode == 0x500);
    one(0xc0d9, 2);
    one(0xe1d9, 2);
    one(0xe8d9, 2);
    one(0xcad9, 2); // FXCH ST(2)
    one(0x18df, 2); // FISTP m16
    CHECK(load(STACK, 2) == 65534 && (fpu.status & 0x23f) == FpInexact);
    one(0x08dd, 2); // FISTTP m64
    CHECK(load(STACK, 8) == 2 && x87_top() == 7);
    one(0x18d9, 2);
    CHECK(load(STACK, 4) == 0x3f800000 && !fpu.occupied);
    one(0x38db, 2); // Empty stack, store indefinite
    CHECK(load(STACK, 8) == 0xc000000000000000ul && load(STACK + 8, 2) == 0xffff);
    CHECK((fpu.status & 0x241) == 0x41 && x87_top() == 1 && !fpu.occupied);
    one(0xe3db, 2);
    for (unsigned i = 0; i < 9; i++)
        one(0xeed9, 2);
    CHECK((fpu.status & 0x241) == 0x241 && fpu.occupied == 0xff && x87_top() == 7);
    one(0xc2dd, 2); // FFREE ST(2)
    CHECK(fpu.occupied == 0xfd);
    one(0xf7d9, 2);
    CHECK(!x87_top());
    one(0xf6d9, 2);
    CHECK(x87_top() == 7);
    one(0xe3db, 2);
    handler_count = 1;
    reg[0] = STACK + StackSize - 8;
    one(0xe8d9, 2);
    u64 last = fpu.ip, start = fpu.status;
    one(0x38db, 2); // inaccessible last 2 bytes of the 80-bit store
    CHECK(pending_trap == GuestAccess && fpu.occupied == 0x80 && fpu.status == start &&
          fpu.ip == last);
    pending_trap = handler_count = 0;
    one(0xe3db, 2);
    static const u64 cases[] = {0,
                                1,
                                0x8000000000000000ul,
                                0x7ff0000000000000ul,
                                0xfff8000000000001ul,
                                0x7ff0000000000001ul,
                                0x7ffffffffffffffful,
                                0x3ff0000010000000ul,
                                0x380fffffc0000000ul,
                                0x380fffffc0000001ul,
                                0x380fffffdffffffful,
                                0x380fffffe0000000ul,
                                0x380fffffe0000001ul,
                                0x380ffffffffffffful,
                                0xb80ffffffffffffful,
                                0x47effffff0000000ul,
                                0xc3e0000000000000ul,
                                0x43e0000000000000ul};
    u64 x = 0x1293acb823de2ul;
    for (unsigned mode = 0; mode < 4; mode++) {
        u16 cw = 0x37f | (mode << 10);
        for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); i++)
            extended_oracle(cases[i], cw);
        for (unsigned i = 0; i < 4096; i++) {
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            extended_oracle(x, cw);
        }
    }
    CHECK(fpu.mxcsr == 0xffc1);
    one(0xe3db, 2);
    set_mxcsr(0x1f80);
}
