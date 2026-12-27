// The -O2 reports start their counting loops with these exact encodings.
static void counting(void) {
    reg[10] = 0x8000000000000011ul;
    negative = overflow = carry = zero = parity = 1;
    one(0xdab80f4df3ul, 5); // popcnt r11,r10
    CHECK(reg[11] == 3 && !(negative | overflow | carry | zero | parity));
    one(0xdabd0f4df3ul, 5); // lzcnt r11,r10
    CHECK(!reg[11] && !carry && zero);
    one(0xdabc0f4df3ul, 5); // tzcnt r11,r10
    CHECK(!reg[11] && !carry && zero);
    reg[10] = 1ul << 32;
    one(0xdab80f45f3ul, 5);
    CHECK(!reg[11] && zero && !carry && !parity);
    one(0xdabd0f45f3ul, 5);
    CHECK(reg[11] == 32 && carry && !zero);
    one(0xdabc0f45f3ul, 5);
    CHECK(reg[11] == 32 && carry && !zero);
    reg[1] = 0x4008000100000080ul;
    one(0xc1bc0f48, 4); // bsf rax,rcx
    CHECK(reg[0] == 7 && !zero);
    one(0xc1bd0f48, 4);
    CHECK(reg[0] == 62 && !zero);
    reg[0] = ~0ul;
    one(0xc1bd0f66, 4);
    CHECK(reg[0] == 0xffffffffffff0007ul);
    one(0xc1bc0ff366ul, 5); // either prefix order
    CHECK(reg[0] == 0xffffffffffff0007ul && !carry && !zero);
    one(0xc1bd0f66f3ul, 5);
    CHECK(reg[0] == 0xffffffffffff0008ul && !carry && !zero);
    reg[1] = 0;
    one(0xc1bc0f, 3);
    CHECK(zero); // destination is undefined for BSF or BSR of zero
    one(0xc1bd0f, 3);
    CHECK(zero);
    reg[11] = 0x0102030405060708ul;
    one(0xcb0f49, 3);
    CHECK(reg[11] == 0x0807060504030201ul && zero);
    one(0xcb0f41, 3);
    CHECK(reg[11] == 0x01020304ul && zero);
    encode(exe.bytes + 31, 8, 0x8000000700000000ul);
    one(0x1c05bd0ful, 7); // BSR eax,[rip+28]
    CHECK(!zero && reg[0] == 31);
    reg[9] = exe.va + 31;
    one(0x31b80f4df3ul, 5); // popcnt r14,[r9], unaligned
    CHECK(reg[14] == 4 && !zero);
    reg[9] = exe.va + Page - 7;
    handler_count = carry = 1;
    one(0x31b80f4df3ul, 5);
    CHECK(pending_trap == GuestAccess && reg[14] == 4 && carry && !zero);
    handler_count = pending_trap = 0;

    arm = 1;
    zero = negative = parity = 1;
    carry = overflow = 0;
    reg[11] = 0x8000000000000000ul;
    one(0xdac0116c, 4); // clz x12,x11
    CHECK(reg[12] == 0);
    for (unsigned i = 0; i <= 64; i++) {
        reg[1] = i == 64 ? 0 : 1ul << i;
        one(0xdac01020, 4); // clz x0,x1
        CHECK(reg[0] == (i == 64 ? 64 : 63 - i));
        one(0x5ac01020, 4);
        CHECK(reg[0] == (i >= 32 ? 32 : 31 - i));
        one(0xdac00020, 4); // rbit x0,x1
        CHECK(reg[0] == (i == 64 ? 0 : 1ul << (63 - i)));
        one(0x5ac00020, 4);
        CHECK(reg[0] == (i >= 32 ? 0 : 1ul << (31 - i)));
    }
    reg[1] = ~0ul;
    one(0xdac01420, 4);
    CHECK(reg[0] == 63);
    reg[1] = 0xffffffffbffffffful;
    one(0x5ac01420, 4);
    CHECK(reg[0] == 0);
    reg[1] = 0x0102030405060708ul;
    one(0xdac00420, 4);
    CHECK(reg[0] == 0x0201040306050807ul);
    one(0xdac00820, 4);
    CHECK(reg[0] == 0x0403020108070605ul);
    one(0xdac00c20, 4);
    CHECK(reg[0] == 0x0807060504030201ul);
    one(0x5ac00820, 4);
    CHECK(reg[0] == 0x08070605ul);
    one(0xdac013e0, 4); // clz x0,xzr
    CHECK(reg[0] == 64);
    u64 sp = reg[31];
    one(0xdac0003f, 4); // rbit xzr,x1
    CHECK(reg[31] == sp && zero && negative && parity && !carry && !overflow);
    for (unsigned i = 0; i < 16; i++)
        vectors[0][i] = 255;
    one(0x0e205800, 4); // cnt v0.8b,v0.8b
    CHECK(decode(vectors[0], 8) == 0x0808080808080808ul && !decode(vectors[0] + 8, 8));
    one(0x2e303800, 4); // uaddlv h0,v0.8b
    CHECK(decode(vectors[0], 8) == 64 && !decode(vectors[0] + 8, 8));
    for (unsigned i = 0; i < 16; i++)
        vectors[1][i] = 255;
    one(0x6e303820, 4);
    CHECK(decode(vectors[0], 8) == 4080);
    one(0x0e703820, 4);
    CHECK(decode(vectors[0], 8) == 0xfffffffcu);
    one(0x4eb03820, 4);
    CHECK(decode(vectors[0], 8) == (u64)-4);
    one(0x4e205821, 4);
    CHECK(decode(vectors[1] + 8, 8) == 0x0808080808080808ul);
    CHECK(zero && negative && parity && !carry && !overflow);
    arm = 0;
}
