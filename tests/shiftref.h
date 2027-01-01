// Independently double or halve a single bit at a time. This also
// handles shifts outside the lane, including -128 and exactly -64.
static u64 slow_shift(u64 x, unsigned bits, unsigned kind, u8 raw, unsigned *qc) {
    u64 sign = 1ul << (bits - 1), mask_bits = sign + (sign - 1);
    int unsign = kind & 1, sat = kind & 4;
    if (raw & 128) {
        u64 fill = !unsign && (x & sign) ? sign : 0;
        unsigned lost = 0;
        for (unsigned i = raw; i < 256; ++i) {
            lost = x & 1;
            x = fill | (x >> 1);
        }
        return (x + ((kind & 2) ? lost : 0)) & mask_bits;
    }
    for (unsigned i = 0; i < raw; i++) {
        u64 twice = (x + x) & mask_bits;
        if (sat && ((unsign ? x : (x ^ twice)) & sign)) {
            *qc = 1;
            return unsign ? mask_bits : x & sign ? sign : sign - 1;
        }
        x = twice;
    }
    return x;
}
#ifdef __aarch64__
// Only the native test binary reads the host FPSR. Restore it inside
// the same asm statement to leave no observable floating-point state.
static void hardware_shift(unsigned kind, unsigned size, const u8 *data, const u8 *counts,
                           const u8 *expected, unsigned qc) {
    u8 output[16];
    u64 before, after;
#define VECTOR_SHIFT(op, shape)                                                                    \
    __asm__ volatile("ldr q0,[%2]\n\tldr q1,[%3]\n\tmrs %0,fpsr\n\tmsr fpsr,xzr\n\t" #op           \
                     " v2." #shape ",v0." #shape ",v1." #shape "\n\tmrs %1,fpsr\n\t"               \
                     "msr fpsr,%0\n\tstr q2,[%4]"                                                  \
                     : "=&r"(before), "=&r"(after)                                                 \
                     : "r"(data), "r"(counts), "r"(output)                                         \
                     : "v0", "v1", "v2", "memory")
#define VECTOR_FORMS(i, op)                                                                        \
    case 4 * i:                                                                                    \
        VECTOR_SHIFT(op, 16b);                                                                     \
        break;                                                                                     \
    case 4 * i + 1:                                                                                \
        VECTOR_SHIFT(op, 8h);                                                                      \
        break;                                                                                     \
    case 4 * i + 2:                                                                                \
        VECTOR_SHIFT(op, 4s);                                                                      \
        break;                                                                                     \
    case 4 * i + 3:                                                                                \
        VECTOR_SHIFT(op, 2d);                                                                      \
        break
    switch (kind * 4 + size) {
        VECTOR_FORMS(0, sshl);
        VECTOR_FORMS(1, ushl);
        VECTOR_FORMS(2, srshl);
        VECTOR_FORMS(3, urshl);
        VECTOR_FORMS(4, sqshl);
        VECTOR_FORMS(5, uqshl);
        VECTOR_FORMS(6, sqrshl);
        VECTOR_FORMS(7, uqrshl);
    default:
        quit(253);
    }
#undef VECTOR_FORMS
#undef VECTOR_SHIFT
    for (unsigned i = 0; i < 16; i++)
        CHECK(output[i] == expected[i]);
    CHECK(((after >> 27) & 1) == qc);
}
#endif
static void shift_trials(unsigned size, unsigned kind, unsigned shape) {
    unsigned w = 1u << size;
    int scalar = shape == 2;
    unsigned span = scalar ? w : shape ? 16 : 8;
    unsigned base = 0x0e204400 | ((kind & 1) << 29) | ((kind & 2) << 11) | ((kind & 4) << 9) |
                    (size << 22) | ((shape ? 1u : 0u) << 30) | (scalar << 28) | (2u << 16) |
                    (1u << 5);
    u64 sign = 1ul << (8 * w - 1), mask_bits = sign + (sign - 1);
    for (unsigned raw = 0; raw < 256; ++raw) {
        for (unsigned trial = 0; trial < 9; ++trial) {
            u8 data[16], counts[16], expected[16] = {0};
            u64 samples[] = {0,         1,         sign - 1,           sign,         sign + 1,
                             mask_bits, sign >> 1, sign + (sign >> 1), random_bits()};
            unsigned qc = 0;
            for (unsigned pos = 0; pos < 16; pos += w) {
                u64 x = (pos ? random_bits() : samples[trial]) & mask_bits;
                encode(data + pos, w, x);
                encode(counts + pos, w, random_bits());
                counts[pos] = (u8)(raw + pos * 17);
                if (pos < span)
                    encode(expected + pos, w, slow_shift(x, w * 8, kind, counts[pos], &qc));
            }
#ifdef __aarch64__
            if (shape == 1)
                hardware_shift(kind, size, data, counts, expected, qc);
#endif
            unsigned d = trial % 3;
            memset(vectors[0], 0xad, 16);
            memcpy(vectors[1], data, 16);
            memcpy(vectors[2], counts, 16);
            unsigned before = 0x10 | (trial == 7 ? 1u << 27 : 0);
            fpu.fpsr = before;
            a64(base | d);
            for (unsigned i = 0; i < 16; i++) {
                CHECK(vectors[d][i] == expected[i]);
                if (d != 1)
                    CHECK(vectors[1][i] == data[i]);
                if (d != 2)
                    CHECK(vectors[2][i] == counts[i]);
            }
            CHECK(fpu.fpsr == (before | (qc << 27)));
        }
    }
}
static void shift_tests(void) {
    for (unsigned kind = 0; kind < 8; kind++)
        for (unsigned size = 0; size < 4; size++) {
            if (size != 3)
                shift_trials(size, kind, 0);
            shift_trials(size, kind, 1);
            if (kind >= 4 || size == 3)
                shift_trials(size, kind, 2);
        }
#ifdef __aarch64__
    static const char ok[] = "AdvSIMD host comparison matched 73728 vector shifts and QC\n";
    call(Write, 2, ok, sizeof ok - 1);
#endif
}
