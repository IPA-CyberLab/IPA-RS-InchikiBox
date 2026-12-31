static void select_lanes(void) {
    arm = 0;
    set_mxcsr(0x1fa2);
    set_x64_status(0xcd5);
    u32 old = x64_status();
    const unsigned unit[] = {4, 8, 2};
    for (unsigned k = 0; k < 3; k++) {
        for (unsigned imm = 0; imm < 256; imm++) {
            for (unsigned i = 0; i < 16; i++) {
                vectors[0][i] = i;
                vectors[1][i] = 0xf0 + i;
            }
            amd(0xc1003a0f66ul | ((u64)(12 + k) << 24) | ((u64)imm << 40), 6);
            for (unsigned i = 0; i < 16; i++) {
                unsigned select = (imm >> (i / unit[k])) & 1;
                CHECK(vectors[0][i] == i + select * 240);
            }
        }
    }
    const unsigned op[] = {0x10, 0x14, 0x15};
    for (unsigned k = 0; k < 3; k++) {
        unsigned width = k == 0 ? 1 : k == 1 ? 4 : 8;
        for (unsigned d = 0; d < 3; d++)
            for (unsigned s = 0; s < 3; s++) {
                u8 previous[3][16];
                for (unsigned r = 0; r < 3; r++)
                    for (unsigned i = 0; i < 16; i++)
                        previous[r][i] = vectors[r][i] = 0x57 * r + i * 47 + 67;
                amd(0x380f66ul | ((u64)op[k] << 24) | ((0xc0ul + d * 8 + s) << 32), 5);
                for (unsigned i = 0; i < 16; i++) {
                    unsigned sign = (i / width + 1) * width - 1;
                    CHECK(vectors[d][i] == previous[previous[0][sign] >= 128 ? s : d][i]);
                    if (d)
                        CHECK(vectors[0][i] == previous[0][i]);
                }
            }
    }
    // MOVNTDQA at 14000113c. The last aligned block fits exactly.
    reg[1] = STACK + StackSize - 16;
    for (unsigned i = 0; i < 16; i++)
        save(reg[1] + i, 1, 0x87 + i);
    amd(0x092a380f66ul, 5);
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[1][i] == 0x87 + i);
    // A zero selection mask still reads its entire memory operand.
    reg[1] += 16;
    handler_count = 1;
    pc = exe.va;
    encode(exe.bytes, 6, 0x00090c3a0f66ul);
    step_x64();
    CHECK(pending_trap == GuestAccess);
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[1][i] == 0x87 + i);
    handler_count = pending_trap = 0;
    CHECK(x64_status() == old && fpu.mxcsr == 0x1fa2);
    set_mxcsr(0x1f80);
}
static void sad_windows(void) {
    for (unsigned imm = 0; imm < 256; imm++) {
        for (unsigned same = 0; same < 2; same++) {
            u8 a[16], b[16];
            for (unsigned i = 0; i < 16; i++) {
                vectors[1][i] = a[i] = 17 * i;
                vectors[2][i] = b[i] = same ? a[i] : 255 - a[i];
            }
            u64 code = same ? 0xc9423a0f66ul : 0xca423a0f66ul;
            amd(code | ((u64)imm << 40), 6);
            for (unsigned i = 0; i < 8; i++) {
                unsigned expected = 0;
                for (unsigned j = 0; j < 4; j++) {
                    int diff = a[(imm & 4) + i + j] - b[(imm & 3) * 4 + j];
                    expected += diff < 0 ? -diff : diff;
                }
                CHECK(decode(vectors[1] + 2 * i, 2) == expected);
            }
        }
    }
    // 8 overlapping blocks of four differences each. No saturation at 255.
    for (unsigned i = 0; i < 16; i++) {
        vectors[1][i] = 0xff;
        vectors[2][i] = 0;
    }
    amd(0x07ca423a0f66ul, 6);
    for (unsigned i = 0; i < 8; i++)
        CHECK(decode(vectors[1] + 2 * i, 2) == 1020);
    // Widened differences and accumulation using both halves on ARM64.
    for (unsigned i = 0; i < 16; i++) {
        vectors[2][i] = i * 9;
        vectors[3][i] = 255 - i * 9;
    }
    a64(0x2e237044); // UABDL v4.8h,v2.8b,v3.8b
    a64(0x6e235044); // UABAL2 v4.8h,v2.16b,v3.16b
    for (unsigned i = 0; i < 8; i++) {
        int high = 255 - 18 * (8 + (int)i);
        CHECK(decode(vectors[4] + 2 * i, 2) == 255 - 18 * i + (high < 0 ? -high : high));
    }
}
