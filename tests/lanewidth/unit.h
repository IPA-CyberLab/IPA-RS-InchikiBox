// Exact read sizes, destructive aliases and side effects not covered by the
// PE's 23 byte strings. The first two encodings reproduce each initial stop.
static void width_prefix(void) {
    encode(vectors[0], 8, 0x80ff017f0000ff80ul);
    amd(0xd820380f66ul, 5); // PMOVSXBW XMM3,XMM0 at RVA 1145
    CHECK(decode(vectors[3], 8) == 0x00000000ffffff80ul);
    CHECK(decode(vectors[3] + 8, 8) == 0xff80ffff0001007ful);
    fpu.fpsr = 1;
    encode(vectors[0], 8, 0x000100000000fffful);
    encode(vectors[0] + 8, 8, 0xffffffff00000001ul);
    a64(0x2e612802); // SQXTUN V2.4H,V0.4S at RVA 1188
    CHECK(decode(vectors[2], 8) == 0x00000001fffffffful && !decode(vectors[2] + 8, 8));
    CHECK(fpu.fpsr == 0x8000001);
}
static void width_xmm(void) {
    const unsigned narrow[] = {1, 1, 1, 2, 2, 4}, wide[] = {2, 4, 8, 4, 8, 8};
    set_x64_status(0xcd5);
    u32 before = x64_status();
    for (unsigned sign = 0; sign <= 1; sign++)
        for (unsigned shape = 0; shape < 6; shape++) {
            unsigned dst = wide[shape], src = narrow[shape], n = 16 * src / dst;
            u64 op = 0x380f66ul | ((u64)((sign ? 0x20 : 0x30) + shape) << 24);
            for (unsigned memory = 0; memory <= 1; memory++) {
                reg[0] = STACK + StackSize - n;
                for (unsigned i = 0; i < n; i += src) {
                    u64 raw = (i / src & 1) ? i : mask(src) - i;
                    save(reg[0] + i, src, raw);
                    encode(vectors[0] + i, src, memory ? 47 : raw);
                }
                amd(op | (memory ? 0 : (0xc0ul << 32)), 5);
                for (unsigned i = 0; i < n; i += src) {
                    u64 wanted = (i / src & 1) ? i : mask(sign ? dst : src) - i;
                    CHECK(decode(vectors[0] + i * dst / src, dst) == wanted);
                }
                CHECK(x64_status() == before);
            }
            // One byte missing must fault before changing the destination.
            handler_count = 1;
            reg[0]++;
            u64 a = decode(vectors[0], 8), b = decode(vectors[0] + 8, 8);
            pc = exe.va;
            encode(exe.bytes, 5, op);
            step_x64();
            CHECK(pending_trap == GuestAccess && x64_status() == before);
            CHECK(decode(vectors[0], 8) == a && decode(vectors[0] + 8, 8) == b);
            pending_trap = handler_count = 0;
        }
    for (unsigned i = 0; i < 8; i++)
        encode(vectors[0] + 2 * i, 2, i == 3 || i == 4 ? 1 : 0x8000 + i);
    amd(0xc041380f66ul, 5); // PHMINPOSUW XMM0,XMM0
    CHECK(decode(vectors[0], 8) == 0x30001 && !decode(vectors[0] + 8, 8) && x64_status() == before);
    for (unsigned operation = 0; operation < 8; operation++) {
        unsigned width = (operation & 1) ? 4 : ((operation & 2) ? 2 : 1);
        u64 high = mask(width);
        for (unsigned j = 0; j < 16; j += width) {
            encode(vectors[0] + j, width, high);
            encode(vectors[1] + j, width, 1);
        }
        amd(0xc100380f66ul | ((u64)(0x38 + operation) << 24), 5);
        u64 expected = !!(operation & 4) == !!(operation & 2) ? high : 1;
        for (unsigned j = 0; j < 16; j += width)
            CHECK(decode(vectors[0] + j, width) == expected);
        CHECK(x64_status() == before);
    }
    for (unsigned combo = 0; combo < 4; combo++) {
        set_x64_status(0xcd5);
        for (unsigned i = 0; i < 16; i++)
            vectors[0][i] = vectors[1][i] = 0;
        vectors[0][0] = 0x80;
        vectors[1][0] = (combo & 1) ? 0x80 : 0;
        vectors[1][15] = (combo & 2) ? 0x20 : 0;
        amd(0xc117380f66ul, 5); // PTEST XMM0,XMM1
        CHECK(x64_status() == (0x602u | ((combo & 1) ? 0 : 64) | ((combo & 2) ? 0 : 1)));
        CHECK(vectors[0][0] == 0x80 && !vectors[0][15] &&
              vectors[1][15] == ((combo & 2) ? 0x20 : 0));
    }
}
static void width_neon(void) {
    // SQXTN, UQXTN, SQXTUN. Include 64-bit source extrema and alias
    // Vd == Vn. Check lower half preservation for the ...2 forms.
    const u32 operations[] = {0x0e214800, 0x2e214800, 0x2e212800};
    const u32 forms[] = {0, 0x40000000, 0x50000000};
    for (unsigned k = 0; k < 3; k++)
        for (unsigned size = 0; size < 3; size++) {
            unsigned w = 1u << size;
            u64 top = 1ul << (16 * w - 1), limit = k ? mask(w) : mask(w) / 2;
            u64 first = k ? 0 : (limit + 1);
            const u64 values[] = {0,   limit,       limit + 1, top - 1,
                                  top, mask(2 * w), -first,    -first - 1};
            const u64 expected[] = {0,
                                    limit,
                                    limit,
                                    limit,
                                    k == 1 ? limit : first,
                                    k == 0 ? mask(w) : (k == 1 ? limit : 0),
                                    first,
                                    k == 1 ? limit : first};
            for (unsigned form = 0; form < 3; form++)
                for (unsigned i = 0; i < 8; i++) {
                    fpu.fpsr = 0x11;
                    set_arm_nzcv(0xb0000000);
                    for (unsigned j = 0; j < 16; j += 2 * w)
                        encode(vectors[0] + j, 2 * w, values[i]);
                    u64 old = decode(vectors[0], 8);
                    u32 op = operations[k] | forms[form] | (size << 22);
                    a64(op);
                    int clipped = (i >= 2 && i <= 4) || (i == 5 && k != 0) || i == 7;
                    CHECK(fpu.fpsr == (0x11u | ((unsigned)clipped << 27)) &&
                          arm_nzcv() == 0xb0000000);
                    if (form == 1)
                        CHECK(decode(vectors[0], 8) == old);
                    for (unsigned j = form == 1 ? 8 : 0; j < 16; j += w) {
                        int lane = form == 0 ? j < 8 : (form == 1 || !j);
                        CHECK(decode(vectors[0] + j, w) == (lane ? expected[i] : 0));
                    }
                    encode(vectors[0], 8, 0);
                    encode(vectors[0] + 8, 8, 0);
                    a64(op);
                    CHECK(fpu.fpsr == (0x11u | ((unsigned)clipped << 27)));
                }
        }
    // Saturation in a discarded lane cannot set QC in the scalar form.
    fpu.fpsr = 0;
    encode(vectors[0], 8, 0xffffffffffff0001ul);
    a64(0x7e214800);
    CHECK(!fpu.fpsr && decode(vectors[0], 8) == 1 && !decode(vectors[0] + 8, 8));
}
