// A host-only differential check. These native operations never receive
// instructions or addresses from a guest. Cross builds execute no code.
#if defined(__x86_64__)
static int native_bmi(void) {
    unsigned a, b, c, d;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0u), "c"(0u));
    if (a < 7)
        return 0;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7u), "c"(0u));
    if ((b & 0x108) != 0x108)
        return 0;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0x80000001u), "c"(0u));
    return c & 1; // LAHF in long mode
}
static void hardware_bmi(unsigned k, unsigned w, u64 x, u64 y, u64 expected, u64 bottom) {
    // Start with ZF=PF=1 and other arithmetic flags clear. Using LAHF
    // avoids a stack push into the compiler's red zone.
    u64 result, flags = y, low = 0;
#define TEST_BMI(op)                                                                               \
    __asm__ volatile("cmpq %%rax,%%rax\n\t" op "\n\tseto %%al\n\tlahf"                             \
                     : "=&r"(result), "+a"(flags)                                                  \
                     : "c"(x), "d"(y)                                                              \
                     : "cc")
#define TEST_MUL(op)                                                                               \
    __asm__ volatile("cmpq %%rax,%%rax\n\t" op "\n\tseto %%al\n\tlahf"                             \
                     : "=&r"(result), "+a"(flags), "=&r"(low)                                      \
                     : "c"(x), "d"(y)                                                              \
                     : "cc")
    switch (k + (w == 8 ? 0 : 13)) {
    case 0:
        TEST_BMI("andnq %%rcx,%%rax,%q0");
        break;
    case 1:
        TEST_BMI("bextrq %%rax,%%rcx,%q0");
        break;
    case 2:
        TEST_BMI("blsiq %%rcx,%q0");
        break;
    case 3:
        TEST_BMI("blsrq %%rcx,%q0");
        break;
    case 4:
        TEST_BMI("blsmskq %%rcx,%q0");
        break;
    case 5:
        TEST_BMI("bzhiq %%rax,%%rcx,%q0");
        break;
    case 6:
        TEST_MUL("mulxq %%rcx,%q2,%q0");
        break;
    case 7:
        TEST_BMI("pdepq %%rcx,%%rax,%q0");
        break;
    case 8:
        TEST_BMI("pextq %%rcx,%%rax,%q0");
        break;
    case 9:
        TEST_BMI("rorxq $87,%%rcx,%q0");
        break;
    case 10:
        TEST_BMI("shlxq %%rax,%%rcx,%q0");
        break;
    case 11:
        TEST_BMI("shrxq %%rax,%%rcx,%q0");
        break;
    case 12:
        TEST_BMI("sarxq %%rax,%%rcx,%q0");
        break;
    case 13:
        TEST_BMI("andnl %%ecx,%%eax,%k0");
        break;
    case 14:
        TEST_BMI("bextrl %%eax,%%ecx,%k0");
        break;
    case 15:
        TEST_BMI("blsil %%ecx,%k0");
        break;
    case 16:
        TEST_BMI("blsrl %%ecx,%k0");
        break;
    case 17:
        TEST_BMI("blsmskl %%ecx,%k0");
        break;
    case 18:
        TEST_BMI("bzhil %%eax,%%ecx,%k0");
        break;
    case 19:
        TEST_MUL("mulxl %%ecx,%k2,%k0");
        break;
    case 20:
        TEST_BMI("pdepl %%ecx,%%eax,%k0");
        break;
    case 21:
        TEST_BMI("pextl %%ecx,%%eax,%k0");
        break;
    case 22:
        TEST_BMI("rorxl $87,%%ecx,%k0");
        break;
    case 23:
        TEST_BMI("shlxl %%eax,%%ecx,%k0");
        break;
    case 24:
        TEST_BMI("shrxl %%eax,%%ecx,%k0");
        break;
    default:
        TEST_BMI("sarxl %%eax,%%ecx,%k0");
        break;
    }
#undef TEST_MUL
#undef TEST_BMI
    CHECK(expected == result);
    if (k == 6)
        CHECK(low == bottom);
    u32 actual = ((flags >> 8) & 0xd5) | ((flags & 1) << 11);
    unsigned defined = k >= 6 ? 0x8d5 : k == 1 ? 0x841 : 0x8c1;
    u32 modeled = carry | parity << 2 | auxiliary << 4 | zero << 6 | negative << 7 | overflow << 11;
    CHECK(!((actual ^ modeled) & defined));
}
#else
static int native_bmi(void) {
    return 0;
}
static void hardware_bmi(unsigned k, unsigned w, u64 x, u64 y, u64 expected, u64 bottom) {
    (void)k;
    (void)w;
    (void)x;
    (void)y;
    (void)expected;
    (void)bottom;
    quit(252);
}
#endif
