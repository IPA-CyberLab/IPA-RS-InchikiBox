// Verify immediate selection independently of the fixed PE. GPR and
// vector writes differ for a byte, a word or a signed narrow result.
static void element_signs(void) {
    reg[2] = ~0ul;
    vectors[0][3] = 0x80;
    a64(0x0e072c02); // SMOV W2,V0.B[3], first stop at RVA 1138
    CHECK(reg[2] == 0xffffff80ul);
    set_arm_nzcv(0xa0000000);
    fpu.fpsr = 0x8000010;
    for (unsigned shift = 0; shift < 3; shift++)
        for (unsigned q = shift == 2; q < 2; q++)
            for (unsigned lane = 0; lane < (16u >> shift); lane++) {
                unsigned w = 1u << shift, imm = (lane * 2 + 1) << shift;
                for (unsigned neg = 0; neg <= 1; neg++) {
                    for (unsigned i = 0; i < 16; i++)
                        vectors[4][i] = 0x41 + i;
                    encode(vectors[4] + lane * w, w, neg ? -3 : 7);
                    reg[31] = STACK + StackSize;
                    u32 bits = 0x0e002c80 | (q << 30) | (imm << 16);
                    a64(bits | 3);
                    CHECK(reg[3] == (neg ? (q ? ~2ul : 0xfffffffdul) : 7));
                    a64(bits | 31);
                    CHECK(reg[31] == STACK + StackSize && arm_nzcv() == 0xa0000000 &&
                          fpu.fpsr == 0x8000010);
                }
            }
}
static void element_bytes(void) {
    reg[8] = ~0ul;
    vectors[0][3] = 0x81;
    amd(0x03c0143a0f4166ul, 7); // PEXTRB R8D,XMM0,3, first stop at RVA 1145
    CHECK(reg[8] == 0x81);
    set_x64_status(0xcd5);
    u32 flags = x64_status();
    for (unsigned op = 0; op < 4; op++) {
        unsigned w = 1u << op;
        u64 rex = w == 8 ? 0x4d : 0x45;
        // REX.R and REX.B select XMM10 and R11. PEXTRW also has a
        // reversed register-only encoding, including REX.R/B.
        u64 base = 0x3a0f0066ul | (rex << 8) | (0xd3ul << 40);
        u64 ext = base | ((u64)(0x14 + (op == 3 ? 2 : op)) << 32);
        u64 ins = w == 2 ? 0xd3c40f4566ul : (base | ((w == 1 ? 0x20ul : 0x22ul) << 32));
        for (unsigned imm = 0; imm < 256; imm++) {
            unsigned pos = (imm * w) & 15;
            for (unsigned i = 0; i < 16; i++)
                vectors[10][i] = 0x90 + i;
            reg[11] = ~0ul;
            amd(ext | ((u64)imm << 48), 7);
            CHECK(reg[11] == decode(vectors[10] + pos, w));
            if (w == 2) {
                reg[11] = ~0ul;
                amd(0xdac50f4566ul | ((u64)imm << 40), 6);
                CHECK(reg[11] == decode(vectors[10] + pos, 2));
            }
            reg[11] = 0x0706050403020100ul;
            amd(ins | ((u64)imm << (w == 2 ? 40 : 48)), w == 2 ? 6 : 7);
            for (unsigned i = 0; i < 16; i++)
                CHECK(vectors[10][i] == (i >= pos && i < pos + w ? i - pos : 0x90 + i));
            CHECK(x64_status() == flags);
        }
    }
    // Index 4 in the ModRM r/m field uses the low byte of RSP.
    reg[4] = 0x1122334455667788ul;
    amd(0x0fc4203a0f66ul, 6);
    CHECK(vectors[0][15] == 0x88 && reg[4] == 0x1122334455667788ul);
    reg[4] = STACK + StackSize;
}
static void element_mask(void) {
    u32 control = fpu.mxcsr;
    set_x64_status(0xcd5);
    u32 flags = x64_status();
    for (unsigned form = 0; form < 3; form++)
        for (unsigned imm = 0; imm < 256; imm++) {
            for (unsigned j = 0; j < 4; j++) {
                encode(vectors[0] + j * 4, 4, 0x7f800001 + j);
                encode(vectors[1] + j * 4, 4, 0xffc00001 + j);
            }
            reg[0] = STACK + StackSize - 4;
            save(reg[0], 4, 0xaabbccdd);
            unsigned from = imm >> 6, to = imm >> 4 & 3;
            u32 v = form == 0 ? 0x7f800001 + from : form == 1 ? 0xffc00001 + from : 0xaabbccdd;
            u8 modrm_byte = form == 2 ? 0 : 0xc0 + form;
            amd(0x213a0f66ul | ((u64)modrm_byte << 32) | ((u64)imm << 40), 6);
            for (unsigned j = 0; j < 4; j++) {
                u32 expected = imm & (1u << j) ? 0 : j == to ? v : 0x7f800001 + j;
                CHECK(decode(vectors[0] + 4 * j, 4) == expected);
            }
            reg[1] = ~0ul;
            amd(0xc1173a0f66ul | ((u64)imm << 40), 6);
            CHECK(reg[1] == decode(vectors[0] + (imm & 3) * 4, 4) && x64_status() == flags &&
                  fpu.mxcsr == control);
        }
}
static void element_bounds(void) {
    // PINSRB XMM0,[RIP+10],6. The address points past the immediate.
    pc = exe.va;
    encode(exe.bytes, 5, 0x05203a0f66ul);
    encode(exe.bytes + 5, 4, 10);
    exe.bytes[9] = 6;
    exe.bytes[19] = 0x98;
    exe.bytes[20] = 0x73;
    arm = 0;
    step_x64();
    CHECK(!pending_trap && pc == exe.va + 10 && vectors[0][6] == 0x73);
    const u64 read[] = {0x00203a0f66ul, 0x00c40f66ul, 0x00223a0f66ul, 0x00223a0f4866ul,
                        0xff00213a0f66ul};
    const u64 write[] = {0x00143a0f66ul, 0x00153a0f66ul, 0x00163a0f66ul, 0x00163a0f4866ul,
                         0x00173a0f66ul};
    const unsigned width[] = {1, 2, 4, 8, 4};
    for (unsigned k = 0; k < 5; k++) {
        unsigned w = width[k], n = 6 + (k == 3);
        reg[0] = STACK + StackSize - w;
        save(reg[0] - 1, 1, 0x74);
        save(reg[0], w, 0xfedcba9876543210ul);
        amd(read[k], n - (k == 1));
        u64 expected = k == 4 ? 0 : 0xfedcba9876543210ul & mask(w);
        CHECK(decode(vectors[0], w) == expected);
        save(reg[0], w, 1);
        amd(write[k], n);
        CHECK(load(reg[0], w) == expected && load(reg[0] - 1, 1) == 0x74);
        for (unsigned store = 0; store < 2; store++) {
            reg[0] = STACK + StackSize - w + 1;
            u64 old = load(STACK + StackSize - 8, 8), lo = decode(vectors[0], 8),
                hi = decode(vectors[0] + 8, 8);
            handler_count = 1;
            pc = exe.va;
            encode(exe.bytes, store ? n : n - (k == 1), store ? write[k] : read[k]);
            step_x64();
            CHECK(pending_trap == GuestAccess && load(STACK + StackSize - 8, 8) == old);
            CHECK(decode(vectors[0], 8) == lo && decode(vectors[0] + 8, 8) == hi);
            pending_trap = handler_count = 0;
        }
    }
}
