// Each input is a power of two and each factor is one. The low four
// bits of the numeric sum identify the exact set of active input lanes.
static void dot_masks(void) {
    const u32 fp32[] = {0,          0x3f800000, 0x40000000, 0x40400000, 0x40800000, 0x40a00000,
                        0x40c00000, 0x40e00000, 0x41000000, 0x41100000, 0x41200000, 0x41300000,
                        0x41400000, 0x41500000, 0x41600000, 0x41700000};
    const u64 fp64[] = {0, 0x3ff0000000000000ul, 0x4000000000000000ul, 0x4008000000000000ul};
    arm = 0;
    set_mxcsr(0x1f80);
    set_x64_status(0xcd5);
    u32 old = x64_status();
    for (unsigned w = 4; w <= 8; w *= 2) {
        for (unsigned imm = 0; imm < 256; imm++) {
            for (unsigned i = 0; i < 16 / w; i++) {
                encode(vectors[1] + i * w, w, w == 4 ? fp32[1 << i] : fp64[1 << i]);
                encode(vectors[2] + i * w, w, w == 4 ? fp32[1] : fp64[1]);
            }
            u64 code = w == 4 ? 0xca403a0f66ul : 0xca413a0f66ul;
            amd(code | ((u64)imm << 40), 6);
            u64 sum = w == 4 ? fp32[imm >> 4] : fp64[(imm >> 4) & 3];
            for (unsigned i = 0; i < 16 / w; i++)
                CHECK(decode(vectors[1] + w * i, w) == ((imm & (1u << i)) ? sum : 0));
            CHECK(fpu.mxcsr == 0x1f80 && x64_status() == old);
        }
    }
    // Ordered pair sums differ from a left fold. Each pair loses one.
    const u32 in[] = {0x4c800000, 0x3f800000, 0xcc800000, 0x3f800000};
    for (unsigned i = 0; i < 4; i++) {
        encode(vectors[1] + i * 4, 4, in[i]);
        encode(vectors[2] + i * 4, 4, fp32[1]);
    }
    amd(0xffca403a0f66ul, 6);
    CHECK(fpu.mxcsr == 0x1fa0 && !decode(vectors[1], 8) && !decode(vectors[1] + 8, 8));
    // SNaN and a subnormal in disabled lanes do not participate.
    set_mxcsr(0x1f80);
    encode(vectors[1], 8, 0x7ff0000000000001ul);
    encode(vectors[1] + 8, 8, 1);
    amd(0x03c9413a0f66ul, 6);
    CHECK(!decode(vectors[1], 8) && !decode(vectors[1] + 8, 8) && fpu.mxcsr == 0x1f80);
    // A non-empty input with all outputs disabled still raises invalid.
    encode(vectors[1], 8, 0x7ff0000000000001ul);
    amd(0x10c9413a0f66ul, 6);
    CHECK(!decode(vectors[1], 8) && !decode(vectors[1] + 8, 8) && fpu.mxcsr == 0x1f81);
    set_mxcsr(0x1f80);
    // No fusion: (1+2^-23)*(1-2^-23) rounds to 1 before adding -1.
    encode(vectors[1], 8, 0xbf8000003f800001ul);
    encode(vectors[2], 8, 0x3f8000003f7ffffeul);
    amd(0x31ca403a0f66ul, 6);
    CHECK(fpu.mxcsr == 0x1fa0 && !decode(vectors[1], 8) && !decode(vectors[1] + 8, 8));
    set_mxcsr(0x1f80);
}
static void horizontal_bounds(void) {
    arm = 0;
    // LDDQU 1(%rcx),%xmm2 at 14000113c.
    reg[1] = STACK + StackSize - 32;
    for (unsigned i = 0; i < 32; i++)
        save(reg[1] + i, 1, 81 + i);
    amd(0x0151f00ff2ul, 5);
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[2][i] == 82 + i);
    reg[1] += 16;
    handler_count = 1;
    pc = exe.va;
    step_x64();
    CHECK(pending_trap == GuestAccess);
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[2][i] == 82 + i);
    handler_count = pending_trap = 0;
    // MOVDDUP reads only eight bytes. Duplicating SNaN is a bit copy.
    reg[1] = STACK + StackSize - 8;
    save(reg[1], 8, 0x7ff0000000000123ul);
    amd(0x11120ff2, 4);
    CHECK(decode(vectors[2], 8) == 0x7ff0000000000123ul &&
          decode(vectors[2] + 8, 8) == 0x7ff0000000000123ul);
    for (unsigned high = 0; high < 2; high++) {
        for (unsigned i = 0; i < 4; i++)
            encode(vectors[2] + 4 * i, 4, 0x7f800001 + i);
        amd(high ? 0xd2160ff3u : 0xd2120ff3u, 4);
        for (unsigned i = 0; i < 4; i++)
            CHECK(decode(vectors[2] + 4 * i, 4) == 0x7f800001 + (i & 2) + high);
    }
    CHECK(fpu.mxcsr == 0x1f80);
    encode(vectors[1], 8, 0x8000000080000000ul);
    encode(vectors[1] + 8, 8, 0x8000000000000000ul);
    amd(0xc97c0ff2u, 4); // HADDPS, signed zero sums
    CHECK(decode(vectors[1], 8) == 0x80000000u && decode(vectors[1] + 8, 8) == 0x80000000u);
}
