#ifdef __x86_64__
// Host-only oracle. Explicit encodings distinguish the reversing forms
// without relying on a particular assembler's two-operand notation.
static void native_arithmetic(Extended a, Extended b, u16 cw, unsigned op) {
    u8 left[10], right[10], out[10];
    ext_write(left, a);
    ext_write(right, b);
    u16 status, before;
#define NATIVE(byte)                                                                               \
    __asm__ volatile("fnstcw %[before]\nfninit\nfldcw %[cw]\nfldt %[b]\nfldt %[a]\n"               \
                     ".byte 0xd8," #byte                                                           \
                     "\nfnstsw %[sw]\nfstpt %[result]\nfstp %%st(0)\nfnclex\nfldcw %[before]"      \
                     : [before] "=&m"(before), [sw] "=m"(status), [result] "=m"(out)               \
                     : [cw] "m"(cw), [a] "m"(left), [b] "m"(right)                                 \
                     : "memory")
    switch (op) {
    case FpAdd:
        NATIVE(0xc1);
        break;
    case FpSub:
        NATIVE(0xe1);
        break;
    case FpMul:
        NATIVE(0xc9);
        break;
    default:
        NATIVE(0xf1);
    }
#undef NATIVE
    fpu.control = cw;
    fpu.status = 0;
    Extended expected = ext_read(out);
    Extended got = ext_binary(op, a, b);
    CHECK(expected.high == got.high && expected.sig == got.sig);
    CHECK((status & 0x23f) == fpu.status);
}
static u64 math_input(u64 *seed) {
    u64 x = *seed;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *seed = x;
    return x;
}
static void sqrt_oracle(Extended x, u16 cw) {
    u8 source[10], result[10];
    u16 sw, before;
    ext_write(source, x);
    __asm__ volatile("fnstcw %[before]\nfninit\nfldcw %[cw]\nfldt %[src]\nfsqrt\n"
                     "fnstsw %[sw]\nfstpt %[out]\nfnclex\nfldcw %[before]"
                     : [before] "=&m"(before), [sw] "=m"(sw), [out] "=m"(result)
                     : [cw] "m"(cw), [src] "m"(source)
                     : "memory");
    fpu.status = 0;
    fpu.control = cw;
    Extended actual = ext_square_root(x), native = ext_read(result);
    CHECK(actual.sig == native.sig && actual.high == native.high);
    CHECK(fpu.status == (sw & 0x23f));
}
static void sqrt_samples(void) {
    static const Extended edges[] = {{0},
                                     {1, 0},
                                     {2, 0},
                                     {EXT_INTEGER - 1, 0},
                                     {EXT_INTEGER, 0},
                                     {1, 1},
                                     {EXT_INTEGER, 1},
                                     {EXT_INTEGER, ExtBias - 1},
                                     {~0ul, ExtBias - 1},
                                     {EXT_INTEGER, ExtBias},
                                     {EXT_INTEGER + 1, ExtBias},
                                     {EXT_INTEGER + 2, ExtBias},
                                     {~0ul, ExtBias},
                                     {EXT_INTEGER, ExtBias + 1},
                                     {EXT_INTEGER + 1, ExtBias + 1},
                                     {~0ul, ExtBias + 1},
                                     {EXT_INTEGER, ExtBias + 2},
                                     {~0ul, ExtInf - 1},
                                     {0, ExtInf},
                                     {EXT_INTEGER, ExtInf},
                                     {EXT_INTEGER + 1, ExtInf},
                                     {EXT_INTEGER | EXT_QUIET | 12, ExtInf}};
    u64 seed = 0x814a9f31b6ul;
    for (unsigned mode = 0; mode < 4; mode++)
        for (unsigned pc = 0; pc < 4; pc++) {
            if (pc == 1)
                continue;
            u16 cw = 0x7f | (pc << 8) | (mode << 10);
            for (unsigned i = 0; i < sizeof edges / sizeof *edges; i++) {
                Extended x = edges[i];
                sqrt_oracle(x, cw);
                x.high |= 0x8000;
                sqrt_oracle(x, cw);
            }
            for (unsigned i = 0; i < 4096; i++) {
                u64 bits = math_input(&seed);
                u16 exponent = math_input(&seed) & ExtInf;
                if (i % 16 == 0)
                    exponent = 0;
                sqrt_oracle((Extended){exponent ? bits | EXT_INTEGER : bits, exponent}, cw);
            }
        }
}
static void arithmetic_oracle(void) {
    u64 seed = 0x71003fa53ul;
    static const Extended edges[] = {{0, 0},
                                     {0, 0x8000},
                                     {EXT_INTEGER, ExtBias},
                                     {EXT_INTEGER, ExtBias | 0x8000},
                                     {~0ul, ExtBias},
                                     {EXT_INTEGER, 1},
                                     {1, 0},
                                     {~0ul, ExtInf - 1},
                                     {EXT_INTEGER, ExtInf},
                                     {EXT_INTEGER, 0xffff},
                                     {EXT_INTEGER | EXT_QUIET | 7, ExtInf},
                                     {EXT_INTEGER | 3, 0xffff}};
    for (unsigned mode = 0; mode < 4; mode++)
        for (unsigned p = 0; p < 4; p++)
            if (p != 1) {
                u16 cw = 0x7f | (p << 8) | (mode << 10);
                // Results very close to the smallest normal can round
                // to that number with or without an underflow flag.
                u64 unit = 1ul << (p == 0 ? 40 : p == 2 ? 11 : 0);
                const u64 offsets[] = {1,        unit / 4, unit / 4 + 1, unit / 2, unit / 2 + 1,
                                       unit - 1, unit,     unit + 1};
                for (unsigned i = 0; i < sizeof offsets / sizeof *offsets; i++) {
                    Extended x = {EXT_INTEGER, 1}, y = {offsets[i], 0};
                    native_arithmetic(x, y, cw, FpSub);
                    y = (Extended){EXT_INTEGER + offsets[i], ExtBias};
                    native_arithmetic(x, y, cw, FpDiv);
                }
                for (unsigned op = 0; op < 4; op++) {
                    for (unsigned i = 0; i < sizeof(edges) / sizeof(*edges); i++)
                        for (unsigned j = 0; j < sizeof(edges) / sizeof(*edges); j++)
                            native_arithmetic(edges[i], edges[j], cw, op);
                    for (unsigned i = 0; i < 2048; i++) {
                        u64 x = math_input(&seed), y = math_input(&seed);
                        u16 xe = math_input(&seed), ye = math_input(&seed);
                        if (i & 1) {
                            xe = ExtBias + ((xe & 0x8000) | (xe & 31)) - 16;
                            ye = ExtBias + ((ye & 0x8000) | (ye & 31)) - 16;
                        }
                        Extended a = {x | EXT_INTEGER, xe}, b = {y | EXT_INTEGER, ye};
                        native_arithmetic(a, b, cw, op);
                    }
                }
            }
}
#endif
static void test_square_root(void) {
    one(0xe3db, 2);
    one(0xfad9, 2);
    CHECK(fpu.status == (X87Stack | FpInvalid) && fpu.occupied == 1);
    static const u64 root2[] = {0xb504f30000000000ul, 0, 0xb504f333f9de6800ul,
                                0xb504f333f9de6484ul};
    for (unsigned pc = 0; pc < 4; pc++) {
        if (pc == 1)
            continue;
        one(0xe3db, 2);
        fpu.control = 0x7f | (pc << 8);
        x87_push((Extended){EXT_INTEGER, ExtBias + 1});
        fpu.status |= X87C1;
        one(0xfad9, 2);
        CHECK(fpu.opcode == 0x1fa && x87_top() == 7 && fpu.occupied == 0x80);
        CHECK(x87_read(7).high == ExtBias && x87_read(7).sig == root2[pc]);
        CHECK((fpu.status & 0x23f) == (FpInexact | (pc == 2 ? X87C1 : 0)));
    }
    one(0xe3db, 2);
    x87_push((Extended){0, 0x8000});
    one(0xfad9, 2);
    CHECK(x87_read(7).high == 0x8000 && !x87_read(7).sig && !(fpu.status & 0x23f));
    x87_push((Extended){EXT_INTEGER, 0xbfff});
    one(0xfad9, 2);
    CHECK(x87_read(6).high == ext_indefinite.high && x87_read(6).sig == ext_indefinite.sig);
    CHECK((fpu.status & 0x23f) == FpInvalid);
    one(0xe3db, 2);
}
static void test_arithmetic(void) {
    arm = 0;
    test_square_root();
    reg[0] = STACK;
    one(0xe3db, 2);
    set_mxcsr(0xffc1);
    save(STACK, 4, 3);
    one(0x00db, 2); // FILD 3
    one(0xe8d9, 2);
    one(0xe9de, 2); // FSUBP ST(1),ST(0)
    CHECK(x87_top() == 7 && ext_to_integer(x87_read(7), 4, 0) == 2);
    one(0x38da, 2); // FIDIVR 3 / 2
    CHECK(ext_to_float(x87_read(7), 8) == 0x3ff8000000000000ul);
    one(0xe8d9, 2);
    one(0xe9db, 2); // FUCOMI 1,1.5
    CHECK(carry && !parity && !zero && !overflow && !negative && !auxiliary);
    one(0xc1da, 2); // FCMOVB
    one(0xd9de, 2); // FCOMPP
    CHECK(!fpu.occupied && (fpu.status & 0x4500) == 0x4000);
    one(0xeed9, 2);
    one(0xe8d9, 2);
    one(0xf1d8, 2); // 1/0
    CHECK((fpu.status & FpDivide) && x87_read(6).high == ExtInf);
    one(0xe3db, 2);
    one(0xeed9, 2);
    one(0xf0d8, 2); // 0/0
    CHECK((fpu.status & FpInvalid) && ext_nan(x87_read(7)));
    one(0xe2db, 2);
    one(0xe8df, 2);
    CHECK(!fpu.occupied && carry && parity && zero && !(fpu.status & FpInvalid));
    one(0xe3db, 2);
    for (unsigned precision = 0; precision <= 3; precision++)
        if (precision != 1) {
            fpu.control = 0x7f | (precision << 8);
            Extended a = {EXT_INTEGER, ExtBias}, b = {EXT_INTEGER, ExtBias - 31};
            Extended r = ext_binary(FpAdd, a, b);
            CHECK(r.high == ExtBias &&
                  r.sig == (precision ? EXT_INTEGER | (1ul << 32) : EXT_INTEGER));
            fpu.status = 0;
            r = ext_binary(FpSub, (Extended){EXT_INTEGER, 1}, (Extended){1, 0});
            if (precision != 3)
                CHECK(r.high == 1 && r.sig == EXT_INTEGER &&
                      fpu.status == (X87C1 | FpInexact | FpDenormal));
            else
                CHECK(!r.high && r.sig == EXT_INTEGER - 1 && fpu.status == FpDenormal);
            r = ext_binary(FpSub, a, a);
            CHECK(!r.sig && !r.high);
            fpu.control |= 0x400;
            r = ext_binary(FpSub, a, a);
            CHECK(!r.sig && r.high == 0x8000);
        }
    handler_count = 1;
    reg[0] = STACK + StackSize - 2;
    one(0xe8d9, 2);
    u16 sw = fpu.status;
    one(0x00dc, 2);
    CHECK(pending_trap == GuestAccess && fpu.status == sw && x87_read(7).sig == EXT_INTEGER);
    pending_trap = handler_count = 0;
    one(0xe3db, 2);
#ifdef __x86_64__
    arithmetic_oracle();
    sqrt_samples();
#endif
    CHECK(fpu.mxcsr == 0xffc1);
    one(0xe3db, 2);
    set_mxcsr(0x1f80);
}
