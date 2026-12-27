// The original executables stopped at POPFQ and MSR NZCV,X0.
static void flag_instructions(void) {
    arm = 0;
    reg[4] = STACK + 504;
    save(reg[4], 8, 0xed7);
    one(0x9d, 1);
    CHECK(reg[4] == STACK + 512 && negative && zero && carry && parity && overflow);
    one(0x9c, 1);
    CHECK(reg[4] == STACK + 504 && load(reg[4], 8) == 0xed7);
    reg[0] = 0x123400ff;
    one(0x9f, 1);
    CHECK(reg[0] == 0x1234d7ff);
    reg[0] = 0;
    one(0x9e, 1);
    CHECK(!negative && !zero && !carry && !parity && overflow);
    one(0xf9, 1);
    CHECK(carry);
    one(0xf5, 1);
    CHECK(!carry);
    one(0xfc, 1);
    one(0x9c66, 2);
    CHECK(reg[4] == STACK + 502 && load(reg[4], 2) == 0xa02);
    one(0x9d66, 2);
    one(0xfd, 1);
    one(0x9c66, 2);
    CHECK(load(reg[4], 2) == 0xe02);
    one(0x9d66, 2);
    one(0x9d, 1);
    one(0xf8, 1);
    CHECK(!carry);
    one(0xfc, 1);
    handler_count = 1;
    reg[4] = exe.va + 8;
    one(0x9c, 1);
    CHECK(reg[4] == exe.va + 8 && pending_trap == GuestAccess);
    pending_trap = 0;
    reg[4] = exe.va + Page - 6;
    one(0x9d, 1);
    CHECK(reg[4] == exe.va + Page - 6 && pending_trap == GuestAccess && overflow && !carry);
    handler_count = pending_trap = 0;

    arm = 1;
    for (unsigned i = 0; i < 16; i++) {
        reg[0] = 0xffffffff0ffffffful | ((u64)i << 28);
        reg[3] = 7;
        one(0xd51b4200, 4);
        one(0x9a8307e4, 4);
        CHECK(reg[4] == ((i & 4) ? 0u : 8u));
        one(0x5a8303e4, 4);
        CHECK(reg[4] == ((i & 4) ? 0u : ~7u));
        one(0xda8307e5, 4);
        CHECK(reg[5] == ((i & 4) ? 0ul : -7ul));
        one(0xda1f03e5, 4);
        CHECK(reg[5] == ((i & 2) ? 0ul : ~0ul));
        one(0xd53b4206, 4);
        CHECK(reg[6] == (u64)i << 28);
    }
    reg[0] = 0x7ffffffffffffffful;
    reg[1] = 0;
    one(0xba010005, 4); // adcs x5,x0,x1
    CHECK(reg[5] == (1ul << 63) && !carry && overflow && negative && !zero);
    reg[0] = 0x80000000;
    one(0x7a010005, 4); // sbcs w5,w0,w1 with borrow
    CHECK(reg[5] == 0x7fffffff && carry && overflow && !negative && !zero);
    reg[0] = 0;
    reg[1] = ~0ul;
    one(0xba010005, 4);
    CHECK(!reg[5] && carry && !overflow && !negative && zero);
    one(0xd51b421f, 4); // msr nzcv,xzr
    one(0xfa010005, 4);
    CHECK(!reg[5] && !carry && !overflow && !negative && zero);
    arm = 0;
    // Exhaust all pairs of byte operands, including incoming carry/borrow.
    for (unsigned a = 0; a < 256; a++)
        for (unsigned b = 0; b < 256; b++)
            for (int sub = 0; sub < 2; sub++)
                for (int c = 0; c < 2; c++) {
                    carry = c;
                    u64 result = x64_alu(2 + sub, a, b, 1);
                    int factor = sub ? -1 : 1;
                    int exact = (int)a + factor * ((int)b + c);
                    int small = (int)(a & 15) + factor * ((int)(b & 15) + c);
                    int signed_sum = (int)(signed char)a + factor * ((int)(signed char)b + c);
                    CHECK(result == (u8)exact && !!carry == (exact < 0 || exact > 255));
                    CHECK(auxiliary == (small < 0 || small > 15));
                    CHECK(overflow == (signed_sum < -128 || signed_sum > 127));
                    CHECK(zero == !result && negative == (result >= 128));
                }
}
