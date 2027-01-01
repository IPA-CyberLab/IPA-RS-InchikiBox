// Exercise rollover without waiting seven minutes or sampling host time.
static u64 sample_ticks;
static u64 simulated_counter(void) {
    return sample_ticks++;
}
static void processor_instructions(void) {
    arm = 0;
    read_guest_ticks = simulated_counter;
    zero = parity = negative = carry = overflow = auxiliary = 1;
    reg[0] = 1ul << 32;
    reg[1] = reg[2] = reg[3] = reg[8] = ~0ul;
    one(0xa20f, 2);
    CHECK(reg[0] == 7 && reg[8] == ~0ul);
    CHECK(reg[3] == 0x68636e49 && reg[2] == 0x42696b69 && reg[1] == 0x4d56786f);
    reg[0] = 1;
    one(0xa20f, 2);
    CHECK(reg[0] == 0x600 && reg[3] == 0x10000 && reg[1] == 0x802000 && reg[2] == 0x6008150);
    reg[0] = 0x80000001;
    one(0xa20f, 2);
    CHECK(!reg[0] && !reg[3] && reg[1] == 1 && reg[2] == 0x28100000);
    reg[0] = 0x80000007;
    one(0xa20f, 2);
    CHECK(!reg[0] && !reg[3] && !reg[1] && reg[2] == 256);
    const u32 basic_max[] = {7, 8, 0xd, 0x3fffffff, 0x50000000, 0x80000009, 0xffffffff};
    for (unsigned i = 0; i < sizeof basic_max / sizeof *basic_max; ++i) {
        reg[0] = basic_max[i];
        reg[1] = 1ul << 32;
        one(0xa20f, 2);
        CHECK(!reg[0] && reg[3] == 0x108 && !reg[1] && !reg[2]);
    }
    const u32 hidden[] = {3, 5, 6, 0x40000000, 0x4fffffff, 0x80000005};
    for (unsigned i = 0; i < sizeof hidden / sizeof *hidden; ++i) {
        reg[0] = hidden[i];
        reg[1] = 0;
        one(0xa20f, 2);
        CHECK(!(reg[0] | reg[1] | reg[2] | reg[3]));
    }
    const u32 empty[] = {7, 8, 0xd, 0x80000009, 0xffffffff};
    for (unsigned i = 0; i < sizeof empty / sizeof *empty; ++i) {
        reg[0] = empty[i];
        reg[1] = reg[2] = reg[3] = ~0ul;
        one(0xa20f, 2);
        CHECK(!(reg[0] | reg[1] | reg[2] | reg[3]));
    }
    sample_ticks = 0x12345678fffffffful;
    reg[0] = reg[1] = reg[2] = reg[3] = ~0ul;
    one(0x310f, 2);
    CHECK(reg[0] == 0xffffffff && reg[1] == ~0ul && reg[2] == 0x12345678 && reg[3] == ~0ul);
    // The final opcode byte is not executable. Do not read the counter
    // until the complete RDTSCP instruction has been fetched.
    handler_count = 1;
    pc = exe.va + Page - 2;
    encode(exe.bytes + Page - 2, 2, 0x010f);
    step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 8 &&
          access_parameters[1] == exe.va + Page);
    CHECK(reg[0] == 0xffffffff && reg[1] == ~0ul && reg[2] == 0x12345678 && reg[3] == ~0ul);
    pending_trap = handler_count = 0;
    one(0xf9010f, 3);
    CHECK(!reg[0] && !reg[1] && reg[2] == 0x12345679 && reg[3] == ~0ul);
    CHECK(zero && carry && overflow && parity && negative && auxiliary);
    arm = 1;
    u64 sp = reg[31];
    one(0xd53be00a, 4);
    CHECK(reg[10] == 10000000);
    one(0xd5033fdf, 4);
    one(0xd53be04b, 4);
    CHECK(reg[11] == 0x1234567900000001ul);
    one(0xd53be05f, 4);
    one(0xd53be01f, 4);
    CHECK(sp == reg[31] && sample_ticks == 0x1234567900000003ul);
    CHECK(arm_nzcv() == 0xf0000000);
    arm = 0;
    read_guest_ticks = 0;
}
