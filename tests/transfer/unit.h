// Transfer the next element without consuming any later element's budget.
static void string_transfer(void) {
    arm = 0;
    set_x64_status(0x891);
    reg[1] = 2;
    reg[6] = STACK + 1;
    reg[7] = STACK + 16;
    save(reg[6], 2, 0x80ff);
    save(reg[7], 8, 0);
    pc = exe.va;
    encode(exe.bytes, 2, 0xa4f3);
    step_x64();
    CHECK(pc == exe.va && reg[1] == 1 && reg[6] == STACK + 2 && reg[7] == STACK + 17);
    CHECK(load(STACK + 16, 8) == 255 && x64_status() == 0xa93);
    step_x64();
    CHECK(pc == exe.va + 2 && !reg[1] && load(STACK + 16, 8) == 0x80ff);
    reg[6] = reg[7] = ~0ul;
    one(0xa548f3, 3);
    one(0xaff266, 3);
    one(0xadf3, 2);
    CHECK(!reg[1] && reg[6] == ~0ul && reg[7] == ~0ul && x64_status() == 0xa93);
    reg[1] = ~0ul;
    reg[7] = STACK + 26;
    reg[0] = 0x10f0e0d0c0b0a090ul;
    one(0xfd, 1);
    one(0xab48, 2);
    one(0xab66, 2);
    CHECK(reg[1] == ~0ul && reg[7] == STACK + 16 && load(STACK + 18, 2) == 0xa090);
    reg[6] = STACK + 26;
    reg[0] = ~0ul;
    one(0xad, 1);
    CHECK(reg[0] == 0xc0b0a090 && reg[6] == STACK + 22 && reg[7] == STACK + 16);
    one(0xfc, 1);
    reg[7] = STACK + 18;
    reg[1] = 2;
    one(0xaff266, 3);
    CHECK(reg[1] == 1 && zero && !carry && parity && reg[7] == STACK + 20);
    reg[0] = 0x4000;
    reg[7] = STACK + 18;
    one(0xaf66f3, 3);
    CHECK(!reg[1] && !zero && carry && overflow && negative);
    // A repeating comparison may fault after matching an earlier byte.
    // Only the completed byte advances indices. Preserve entry RFLAGS.
    handler_count = 1;
    set_x64_status(0x811);
    reg[7] = STACK + StackSize - 1;
    reg[6] = STACK + 3;
    reg[1] = 2;
    save(reg[7], 1, 7);
    save(reg[6], 2, 0x0a07);
    pc = exe.va;
    encode(exe.bytes, 2, 0xa6f3);
    step_x64();
    CHECK(pc == exe.va && !pending_trap && reg[1] == 1);
    step_x64();
    CHECK(pending_trap == GuestAccess && !access_parameters[0] && x64_status() == 0xa13);
    CHECK(reg[1] == 1 && reg[6] == STACK + 4 && reg[7] == STACK + StackSize);
    pending_trap = 0;
    one(0xa4f3, 2);
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 1 && reg[1] == 1);
    CHECK(reg[6] == STACK + 4 && reg[7] == STACK + StackSize && x64_status() == 0xa13);
    handler_count = pending_trap = 0;
}
// Cover every valid multiple-structure arrangement and register wrap.
// Index memory by the stream of lanes rather than by destination register.
static void structure_transfer(void) {
    arm = 1;
    reg[1] = STACK;
    for (unsigned j = 0; j < 64; j++)
        stack[j] = j + 1;
    one(0x4cdf203f, 4); // ld1 {v31.16b,v0.16b,v1.16b,v2.16b}, [x1],#64
    CHECK(reg[1] == STACK + 64 && vectors[31][0] == 1 && vectors[2][15] == 64);
    static const unsigned encoding[] = {7, 10, 6, 2, 8, 4, 0};
    unsigned tested = 0;
    for (unsigned i = 0; i < 7; ++i)
        for (unsigned q = 0; q < 2; ++q)
            for (unsigned s = 0; s < 4; ++s) {
                unsigned count = i < 4 ? i + 1 : i - 2;
                unsigned width = 1u << s, bytes = 8u << q;
                if (i >= 4 && width == 8 && !q)
                    continue;
                ++tested;
                unsigned size = bytes * count;
                u32 insn = 0x0c00003f | (q << 30) | (encoding[i] << 12) | (s << 10);
                reg[1] = STACK + 1;
                reg[4] = 73;
                for (unsigned k = 0; k < size; k++) {
                    stack[1 + k] = 101 + k;
                    stack[128 + k] = 0;
                }
                for (unsigned k = 0; k < count; k++)
                    encode(vectors[(31 + k) & 31] + 8, 8, ~0ul);
                one(insn | 0xc40000, 4);
                CHECK(reg[1] == STACK + 74);
                for (unsigned k = 0; k < size; ++k) {
                    unsigned v = i < 4 ? k / bytes : (k / width) % count;
                    unsigned b = i < 4 ? k % bytes : k / (width * count) * width + k % width;
                    CHECK(vectors[(31 + v) & 31][b] == 101 + k);
                }
                if (!q)
                    for (unsigned k = 0; k < count; k++)
                        CHECK(!decode(vectors[(31 + k) & 31] + 8, 8));
                reg[1] = STACK + 128;
                one(insn | 0x9f0000, 4);
                CHECK(reg[1] == STACK + 128 + size);
                for (unsigned k = 0; k < size; k++)
                    CHECK(stack[128 + k] == 101 + k);
            }
    CHECK(tested == 53);
    reg[31] = STACK + 128;
    one(0x0c4047e1, 4); // ld3 {v1.4h,v2.4h,v3.4h},[sp]
    CHECK(reg[31] == STACK + 128 && vectors[3][3] == stack[139]);
    handler_count = 1;
    reg[1] = reg[0] = STACK + StackSize - 48;
    save(reg[0], 8, 0x123);
    encode(vectors[31], 8, 0x777);
    one(0x4cdf203f, 4);
    CHECK(pending_trap == GuestAccess && !access_parameters[0] && reg[1] == reg[0]);
    CHECK(decode(vectors[31], 8) == 0x777);
    pending_trap = 0;
    one(0x4c9f201f, 4);
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 1 && reg[0] == reg[1]);
    CHECK(load(reg[0], 8) == 0x123);
    handler_count = pending_trap = 0;
}
