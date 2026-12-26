// Windows CONTEXT layouts. The host ABI and its floating-point control state
// never enter this structure.
enum { X64ContextBytes = 1232, ArmContextBytes = 912 };
static unsigned context_bytes(void) {
    return arm ? ArmContextBytes : X64ContextBytes;
}
static unsigned ctx_gpr(unsigned i) {
    return (arm ? 8 : 120) + 8 * i;
}
static unsigned ctx_vec(unsigned i) {
    return (arm ? 272 : 416) + 16 * i;
}
static unsigned ctx_pc(void) {
    return arm ? 264 : 248;
}
static unsigned ctx_sp(void) {
    return arm ? 256 : 152;
}
static u64 caller_pc(void) {
    return arm ? reg[30] : load(reg[4], 8);
}
static u64 caller_sp(void) {
    return arm ? reg[31] : reg[4] + 8;
}
static void capture_context(u8 *out, u64 ip, u64 sp) {
    memset(out, 0, context_bytes());
    if (arm) {
        encode(out, 4, 0x400007);
        encode(out + 784, 4, fpu.fpcr);
        encode(out + 788, 4, fpu.fpsr);
        encode(out + 4, 4,
               ((u32)negative << 31) | ((u32)zero << 30) | ((u32)carry << 29) |
                   ((u32)overflow << 28));
    } else {
        encode(out + 48, 4, 0x10000b);
        encode(out + 52, 4, fpu.mxcsr);
        encode(out + 56, 2, 0x33);
        for (unsigned i = 58; i < 68; i += 2)
            encode(out + i, 2, i == 62 ? 0x53 : 0x2b);
        encode(out + 68, 4,
               0x202 | carry | (parity << 2) | (zero << 6) | (negative << 7) | (overflow << 11));
        encode(out + 256, 2, 0x27f);
        encode(out + 280, 4, fpu.mxcsr);
    }
    for (unsigned r = 0; r < (arm ? 31u : 16u); r++)
        encode(out + ctx_gpr(r), 8, reg[r]);
    memcpy(out + ctx_vec(0), vectors, arm ? 512 : 256);
    encode(out + ctx_sp(), 8, sp);
    encode(out + ctx_pc(), 8, ip);
}
