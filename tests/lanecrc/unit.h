// Raw accumulators for the first 1, 2, 4 and 8 bytes of "123456789".
static void crc_instructions(void) {
    const u64 digits = 0x3837363534333231ul;
    const u32 expected[] = {0x6f0a661c, 0x8caa3b9f, 0x09c50b11, 0x9f787f65};
    arm = 0;
    set_x64_status(0xcd5);
    u32 before = x64_status();
    reg[0] = ~0ul;
    reg[9] = digits;
    amd(0xc1f0380f41f2ul, 6); // CRC32B %r9b,%eax at 140001148
    CHECK(reg[0] == expected[0]);
    reg[0] = 0x3110;
    reg[1] = ~0ul;
    amd(0xccf0380ff2ul, 5); // AH
    CHECK(reg[1] == expected[0]);
    reg[1] = ~0ul;
    reg[0] = 0;
    reg[4] = STACK + 0x31;
    amd(0xccf0380f40f2ul, 6); // SPL, never AH in the presence of REX
    CHECK(reg[1] == expected[0] && reg[4] == STACK + 0x31);
    reg[0] = ~0ul;
    reg[2] = digits;
    amd(0xc2f1380ff266ul, 6);
    CHECK(reg[0] == expected[1]);
    reg[0] = ~0ul;
    amd(0xc2f1380f66f2ul, 6);
    CHECK(reg[0] == expected[1]);
    const u64 ops[] = {0x01f0380ff2ul, 0x01f1380ff266ul, 0x01f1380ff2ul, 0x01f1380f48f2ul};
    for (unsigned k = 0; k < 4; k++) {
        unsigned width = 1u << k, n = 5 + (k & 1);
        reg[1] = STACK + StackSize - width;
        reg[0] = ~0ul;
        save(reg[1], width, digits);
        amd(ops[k], n);
        CHECK(reg[0] == expected[k]);
        reg[1]++;
        reg[0] = digits;
        handler_count = 1;
        pc = exe.va;
        step_x64();
        CHECK(pending_trap == GuestAccess && reg[0] == digits && x64_status() == before);
        pending_trap = handler_count = 0;
    }
    // RIP relative: CRC32L 7(%rip),%eax
    encode(exe.bytes, 5, 0x05f1380ff2ul);
    encode(exe.bytes + 5, 4, 7);
    encode(exe.bytes + 16, 4, digits);
    reg[0] = ~0ul;
    pc = exe.va;
    step_x64();
    CHECK(pc == exe.va + 9 && reg[0] == expected[2] && x64_status() == before);
    arm = 1;
    set_arm_nzcv(0xd0000000);
    for (unsigned k = 0; k < 4; k++) {
        unsigned width = 1u << k;
        u32 op = 0x1ac44042u | (k << 10) | ((k == 3) ? 0x80000000u : 0);
        reg[2] = ~0ul;
        reg[4] = digits;
        a64(op | 0x1000); // CRC32CB w2,w2,w4 at 140001140
        CHECK(reg[2] == expected[k]);
        reg[2] = ~0ul;
        for (unsigned i = 0; i < 8; i += width) {
            reg[4] = digits >> (8 * i);
            a64(op);
        }
        reg[4] = '9';
        a64(0x1ac44042u);
        CHECK(reg[2] == 0x340bc6d9u && arm_nzcv() == 0xd0000000);
    }
    reg[2] = expected[3];
    a64(0x1ac45042u);
    CHECK(reg[2] == 0x1cf96d7c);
    reg[31] = STACK;
    a64(0x9adf5fffu); // WZR and XZR do not alias SP.
    CHECK(reg[31] == STACK && arm_nzcv() == 0xd0000000);
}
