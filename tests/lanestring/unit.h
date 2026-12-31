static void string_controls(void) {
    arm = 0;
    set_x64_status(0xcd5);
    u32 old = x64_status();
    encode(vectors[3], 8, 1ul << 63);
    encode(vectors[3] + 8, 8, 0);
    encode(vectors[2], 8, 0);
    encode(vectors[2] + 8, 8, ~0ul);
    amd(0xda37380f66ul, 5); // PCMPGTQ at 140001151
    CHECK(!decode(vectors[3], 8) && decode(vectors[3] + 8, 8) == ~0ul);
    CHECK(x64_status() == old);
    for (unsigned i = 0; i < 16; i++) {
        vectors[0][i] = i + 1;
        vectors[2][i] = i + 1;
    }
    // Low halves are zero but the full signed lengths both saturate to 16.
    reg[0] = 1ul << 32;
    reg[2] = 1ul << 63;
    reg[1] = ~0ul;
    amd(0x00c2613a0f66ul, 6);
    CHECK(reg[1] == 16 && zero && negative && !carry && !overflow);
    amd(0x00c2613a0f4866ul, 7);
    CHECK(!reg[1] && !zero && !negative && carry && overflow && !parity && !auxiliary);
    // The input and mask destination may both be XMM0.
    amd(0x40c2603a0f4866ul, 7);
    CHECK(decode(vectors[0], 8) == ~0ul && decode(vectors[0] + 8, 8) == ~0ul);
    // A suffix at the physical right edge can match a prefix.
    for (unsigned i = 0; i < 16; i++) {
        vectors[1][i] = 'a' + i;
        vectors[2][i] = 'x';
    }
    vectors[2][15] = 'a';
    reg[0] = 3;
    reg[2] = 16;
    amd(0x0cca603a0f66ul, 6);
    CHECK(decode(vectors[0], 8) == 0x8000 && !decode(vectors[0] + 8, 8));
    // A shorter explicit second length makes the final position invalid.
    reg[2] = 15;
    amd(0x0cca613a0f66ul, 6);
    CHECK(reg[1] == 16 && zero && negative && !carry);
    // A zero logical length does not make an inaccessible operand valid.
    reg[0] = reg[2] = 0;
    reg[1] = STACK + StackSize;
    handler_count = 1;
    pc = exe.va;
    encode(exe.bytes, 6, 0x0009613a0f66ul);
    old = x64_status();
    step_x64();
    CHECK(pending_trap == GuestAccess && reg[1] == STACK + StackSize && x64_status() == old);
    handler_count = pending_trap = 0;
}
#if defined(__x86_64__)
// Fixed test-only instruction sequences. All inputs and results are bytes.
// These functions are never linked into a runtime or guest.
void native_string_controls(const u8 *data, u32 na, u32 nb, u8 *results);
__asm__(".text\n"
        ".type native_string_controls,@function\n"
        "native_string_controls:\n"
        "movdqu (%rdi),%xmm1\n"
        "movdqu 16(%rdi),%xmm2\n"
        "mov %esi,%eax\n"
        "mov %rcx,%rdi\n"
        ".irp kind,e,i\n"
        ".set mode,0\n"
        ".rept 256\n"
        "pcmp\\kind\\()strm $mode,%xmm2,%xmm1\n"
        "movdqu %xmm0,(%rdi)\n"
        "pushfq\n"
        "pop %r8\n"
        "mov %r8d,16(%rdi)\n"
        "pcmp\\kind\\()stri $mode,%xmm2,%xmm1\n"
        "mov %ecx,20(%rdi)\n"
        "pushfq\n"
        "pop %r8\n"
        "mov %r8d,24(%rdi)\n"
        "add $28,%rdi\n"
        ".set mode,mode+1\n"
        ".endr\n"
        ".endr\n"
        "ret\n"
        ".size native_string_controls,.-native_string_controls\n");
static void compare_strings_native(void) {
    u32 a = 1, b, c, d;
    __asm__("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d));
    if (!(c & (1u << 20))) {
        static const char skipped[] = "SSE4.2 host comparison unavailable\n";
        call(Write, 2, (long)skipped, sizeof skipped - 1);
        return;
    }
    static u8 native[2][256][28];
    const u32 lengths[] = {0,  1,  2,  3,   4,   7,    8,    9,           12,
                           15, 16, 17, -1u, -7u, -15u, -16u, 0x80000000u, 0x7fffffffu};
    for (unsigned sample = 0; sample < 64; sample++) {
        u8 data[32];
        for (unsigned i = 0; i < 32; i++) {
            unsigned t = (i + sample + (i >= 16 ? sample % 5 : 0)) % 16;
            data[i] = sample % 4 == 0   ? t + 1
                      : sample % 4 == 1 ? t % 6
                      : sample % 4 == 2 ? 17 * t
                                        : (u8)(i * i + 31 * sample);
        }
        if (sample % 3 == 0)
            data[sample % 16] = 0;
        if (sample % 3 == 1)
            data[16 + (sample * 7) % 16] = 0;
        reg[0] = lengths[sample % 18];
        reg[2] = lengths[(7 * sample + 3) % 18];
        move_vector(vectors[1], data, 16);
        move_vector(vectors[2], data + 16, 16);
        native_string_controls(data, reg[0], reg[2], native[0][0]);
        for (unsigned implicit = 0; implicit < 2; implicit++)
            for (unsigned imm = 0; imm < 256; imm++) {
                const u8 *want = native[implicit][imm];
                u64 instr = 0xca603a0f66ul | ((u64)implicit << 25) | ((u64)imm << 40);
                reg[1] = ~0ul;
                set_x64_status(0xcd5);
                amd(instr, 6);
                CHECK(reg[1] == ~0ul && direction_flag);
                CHECK(decode(vectors[0], 8) == decode(want, 8));
                CHECK(decode(vectors[0] + 8, 8) == decode(want + 8, 8));
                CHECK(!((x64_status() ^ decode(want + 16, 4)) & 0x8d5));
                set_x64_status(0);
                amd(instr | (1ul << 24), 6);
                CHECK(!direction_flag && reg[1] == decode(want + 20, 4));
                CHECK(!((x64_status() ^ decode(want + 24, 4)) & 0x8d5));
            }
    }
    static const char done[] = "SSE4.2 host comparison matched 65536 string operations\n";
    call(Write, 2, (long)done, sizeof done - 1);
}
#endif
