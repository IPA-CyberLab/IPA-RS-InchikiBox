// First unsupported instruction at 140001157 (ROUNDPS with immediate 8).
static void round_lanes(void) {
    arm = 0;
    set_x64_status(0xcd5);
    u32 old = x64_status();
    // With input -2.5, nearest-even and truncation both give -2.
    for (unsigned op = 8; op <= 11; op++) {
        unsigned w = (op & 1) ? 8 : 4;
        for (unsigned rc = 0; rc < 4; rc++) {
            for (unsigned imm = 0; imm < 256; imm++) {
                u32 control = 0x1f80 | (rc << 13) | FpDivide;
                set_mxcsr(control);
                unsigned dir = (imm & 4) ? rc : (imm & 3);
                for (unsigned i = 0; i < 16; i += w) {
                    encode(vectors[1] + i, w, ~0ul);
                    encode(vectors[2] + i, w, w == 4 ? 0xc0200000 : 0xc004000000000000ul);
                }
                amd(0xca003a0f66ul | ((u64)op << 24) | ((u64)imm << 40), 6);
                u64 want = w == 4 ? (dir == 1 ? 0xc0400000 : 0xc0000000)
                                  : (dir == 1 ? 0xc008000000000000ul : 0xc000000000000000ul);
                for (unsigned i = 0; i < 16; i += w)
                    CHECK(decode(vectors[1] + i, w) == (op >= 10 && i ? mask(w) : want));
                CHECK(fpu.mxcsr == (control | ((imm & 8) ? 0 : FpInexact)) && x64_status() == old);
            }
        }
    }
    // An SNaN is quieted even when precision exceptions are suppressed.
    set_mxcsr(0x1f80);
    encode(vectors[2], 8, 0xfff0000000000401ul);
    encode(vectors[2] + 8, 8, 0x3ff8000000000000ul);
    amd(0x08d2093a0f66ul, 6);
    CHECK(decode(vectors[2], 8) == 0xfff8000000000401ul && fpu.mxcsr == 0x1f81);
    CHECK(decode(vectors[2] + 8, 8) == 0x4000000000000000ul);
    // No #D, even with DAZ clear. Existing status bits are sticky.
    for (unsigned daz = 0; daz <= 64; daz += 64) {
        set_mxcsr(0x9f80 | daz);
        encode(vectors[1], 8, 0x8000000000000001ul);
        amd(0x01c90b3a0f66ul, 6);
        CHECK(decode(vectors[1], 8) == (daz ? 0x8000000000000000ul : 0xbff0000000000000ul));
        CHECK(fpu.mxcsr == (0x9f80 | daz | (daz ? 0 : FpInexact)));
    }
    set_mxcsr(0x1fa2);
    encode(vectors[1], 4, 0x3f000000);
    amd(0x08c90a3a0f66ul, 6);
    CHECK(!decode(vectors[1], 4) && fpu.mxcsr == 0x1fa2);
    set_mxcsr(0x1f80);
}
static void round_bounds(void) {
    arm = 0;
    // A RIP-relative source starts after the immediate, not before it.
    encode(exe.bytes, 5, 0x050a3a0f66ul);
    encode(exe.bytes + 5, 4, 6);
    exe.bytes[9] = 9;
    encode(exe.bytes + 16, 4, 0xbfa00000);
    pc = exe.va;
    step_x64();
    CHECK(pc == exe.va + 10 && decode(vectors[0], 4) == 0xc0000000);
    for (unsigned op = 8; op <= 11; op++) {
        unsigned n = op < 10 ? 16 : op == 10 ? 4 : 8;
        reg[0] = STACK + StackSize - n;
        u64 code = 0x0100003a0f66ul | ((u64)op << 24);
        for (unsigned i = 0; i < n; i++)
            save(reg[0] + i, 1, 0);
        save(reg[0], 4, 1);
        amd(code, 6);
        CHECK(decode(vectors[0], 4) == 0);
        set_mxcsr(0x1f80);
        reg[0] += n == 16 ? 16 : 1;
        encode(vectors[0], 8, 1234);
        encode(vectors[0] + 8, 8, 5678);
        handler_count = 1;
        pc = exe.va;
        step_x64();
        CHECK(pending_trap == GuestAccess && fpu.mxcsr == 0x1f80);
        CHECK(decode(vectors[0], 8) == 1234 && decode(vectors[0] + 8, 8) == 5678);
        handler_count = pending_trap = 0;
    }
}
