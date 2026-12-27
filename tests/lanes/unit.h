// Decoder-level regressions. These include the first unsupported
// instructions seen in each unmodified Windows transform routine.
static void supplemental_vectors(void) {
    set_x64_status(0xcd5);
    u32 status = x64_status();
    for (unsigned j = 0; j < 256; j++) {
        for (unsigned i = 0; i < 16; i++) {
            vectors[2][i] = 1 + i;
            vectors[1][i] = j + i;
        }
        amd(0xd100380f66ul, 5); // PSHUFB XMM2,XMM1, RVA 1149
        for (unsigned i = 0; i < 16; i++)
            CHECK(vectors[2][i] == (((i + j) & 128) ? 0 : 1 + ((i + j) & 15)));
        for (unsigned i = 0; i < 16; i++) {
            vectors[2][i] = i + 17;
            vectors[1][i] = i + 1;
        }
        amd(0xd10f3a0f66ul | ((u64)j << 40), 6);
        for (unsigned i = 0; i < 16; i++)
            CHECK(vectors[2][i] == (i + j < 32 ? i + j + 1 : 0));
        CHECK(x64_status() == status);
    }
    for (unsigned i = 0; i < 16; i++)
        vectors[2][i] = 15 - i;
    amd(0xd200380f66ul, 5); // PSHUFB with both operands aliased
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[2][i] == i);
    // Resolve RIP relative to the end of the immediate, not the ModR/M
    // displacement. Any off-by-one address would also be unaligned.
    pc = exe.va;
    encode(exe.bytes, 5, 0x150f3a0f66ul);
    encode(exe.bytes + 5, 4, 22);
    exe.bytes[9] = 7;
    for (unsigned i = 0; i < 16; i++)
        exe.bytes[32 + i] = 0x80 + i;
    step_x64();
    CHECK(!pending_trap && pc == exe.va + 10);
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[2][i] == (i < 9 ? 0x87 + i : i - 9));
    for (unsigned i = 0; i < 8; i++)
        encode(vectors[1] + 2 * i, 2, 0x8000);
    amd(0xc90b380f66ul, 5); // PMULHRSW has no saturation at -1 times -1.
    for (unsigned i = 0; i < 8; i++)
        CHECK(decode(vectors[1] + 2 * i, 2) == 0x8000);
    CHECK(x64_status() == status);
}
static void arm_pairwise(void) {
    for (unsigned i = 0; i < 8; i++) {
        encode(vectors[0] + 2 * i, 2, 50000 + i);
        encode(vectors[1] + 2 * i, 2, 5000 - i);
    }
    a64(0x4e61bc02); // ADDP V2.8H,V0.8H,V1.8H, RVA 1148
    for (unsigned i = 0; i < 4; i++) {
        CHECK(decode(vectors[2] + 2 * i, 2) == 100001 - 65536 + 4 * i);
        CHECK(decode(vectors[2] + 8 + 2 * i, 2) == 9999 - 4 * i);
    }
    encode(vectors[1], 8, ~0ul);
    encode(vectors[1] + 8, 8, 1);
    encode(vectors[2], 8, 30);
    encode(vectors[2] + 8, 8, 40);
    a64(0x4ee2bc22); // ADDP with D == M
    CHECK(!decode(vectors[2], 8) && decode(vectors[2] + 8, 8) == 70);
    a64(0x5ef1b842); // ADDP D2,V2.2D
    CHECK(decode(vectors[2], 8) == 70 && !decode(vectors[2] + 8, 8));
    for (unsigned op = 0; op < 4; op++) {
        for (unsigned size = 0; size < 3; size++) {
            unsigned width = 1u << size;
            for (unsigned j = 1; j <= 2; j++) {
                for (unsigned i = 0; i < 16; i += 2 * width) {
                    encode(vectors[j] + i, width, 0 - (u64)(j + i));
                    encode(vectors[j] + i + width, width, j + i);
                }
            }
            a64(0x4e22a422 | (size << 22) | ((op & 1) << 29) | ((op >> 1) << 11));
            for (unsigned i = 0; i < 16; i += width) {
                u64 x = 1 + (i >= 8) + 2 * (i % 8);
                CHECK(decode(vectors[2] + i, width) ==
                      (op == 1 || op == 2 ? (-x & mask(width)) : x));
            }
        }
    }
    for (unsigned i = 0; i < 16; i++)
        vectors[1][i] = (i & 1) ? 255 : 128;
    a64(0x6e202820); // UADDLP
    for (unsigned i = 0; i < 16; i += 2)
        CHECK(decode(vectors[0] + i, 2) == 383);
    a64(0x4e206820); // SADALP
    for (unsigned i = 0; i < 16; i += 2)
        CHECK(decode(vectors[0] + i, 2) == 254);
    a64(0x0e202821); // SADDLP in place, half vector
    CHECK(!decode(vectors[1] + 8, 8));
    for (unsigned i = 0; i < 8; i += 2)
        CHECK(decode(vectors[1] + i, 2) == 65536 - 129);
    a64(0x2ea06820); // UADALP V0.1D,V1.2S
    CHECK(!decode(vectors[0] + 8, 8) &&
          decode(vectors[0], 8) == 0x00fe00fe00fe00feul + 2 * 0xff7fff7ful);
}
static void arm_signs(void) {
    static const u32 code[] = {0x4e20b821, 0x6e20b821, 0x4e207821, 0x6e207821, 0x4e20a821,
                               0x6e209821, 0x4e209821, 0x4e208821, 0x6e208821};
    for (int x = -128; x < 128; x++) {
        int mag = x < 0 ? -x : x;
        int want[] = {mag,
                      -x,
                      x == -128 ? 127 : mag,
                      x == -128 ? 127 : -x,
                      -(x < 0),
                      -(x <= 0),
                      -(x == 0),
                      -(x > 0),
                      -(x >= 0)};
        for (unsigned j = 0; j < 9; j++) {
            memset(vectors[1], x, 16);
            fpu.fpsr = 1;
            a64(code[j]);
            for (unsigned i = 0; i < 16; i++)
                CHECK(vectors[1][i] == (u8)want[j]);
            CHECK(fpu.fpsr == (x == -128 && (j == 2 || j == 3) ? 0x8000001u : 1u));
        }
    }
    const u32 left[] = {0x80000000, 0x80000000, 1, 0xffffffff};
    const u32 right[] = {0x80000000, 0x40000000, 0x40000000, 0x40000000};
    const u32 result[] = {0x7fffffff, 0xc0000000, 1, 0};
    memcpy(vectors[1], left, 16);
    memcpy(vectors[2], right, 16);
    fpu.fpsr = 2;
    a64(0x6ea2b421); // SQRDMULH V1.4S,V1.4S,V2.4S
    for (unsigned i = 0; i < 4; i++)
        CHECK(decode(vectors[1] + 4 * i, 4) == result[i]);
    CHECK(fpu.fpsr == 0x8000002);
    encode(vectors[1], 8, 0x0001ffff0001fffful);
    encode(vectors[2], 8, 0x4000400040004000ul);
    a64(0x0e62b420); // SQDMULH truncates. QC stays set.
    CHECK(decode(vectors[0], 8) == 0x0000ffff0000fffful && !decode(vectors[0] + 8, 8));
    CHECK(fpu.fpsr == 0x8000002);
}
