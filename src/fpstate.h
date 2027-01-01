#pragma once
// Keep guest status and controls independent of the physical host's FPU.
typedef struct {
    u32 mxcsr, fpcr, fpsr;
    u16 control, status, opcode;
    u8 occupied;
    u64 ip, data;
    u8 st[8][10]; // Raw guest extended values in physical x87 register order.
} FloatState;
#define INITIAL_FLOAT_STATE                                                                        \
    { .mxcsr = 0x1f80, .control = 0x27f }
static FloatState fpu = INITIAL_FLOAT_STATE;
enum {
    FpInvalid = 1,
    FpDenormal = 2,
    FpDivide = 4,
    FpOverflow = 8,
    FpUnderflow = 16,
    FpInexact = 32
};
enum { NearestEven, RoundDown, RoundUp, TowardZero, NearestAway };
static unsigned fp_rounding(void) {
    if (!arm)
        return (fpu.mxcsr >> 13) & 3;
    unsigned r = (fpu.fpcr >> 22) & 3;
    return ((r & 1) << 1) | (r >> 1);
}
static void fp_status(unsigned flags) {
    if (arm) {
        fpu.fpsr |= (flags & FpInvalid) | ((flags & 60) >> 1);
        if ((flags & FpDenormal) && (fpu.fpcr & (1u << 24)))
            fpu.fpsr |= 128;
    } else
        fpu.mxcsr |= flags;
}
static int valid_mxcsr(u32 value) {
    return !(value >> 16) && (value & 0x1f80) == 0x1f80;
}
static void set_mxcsr(u32 value) {
    if (!valid_mxcsr(value))
        fail("unsupported MXCSR control or unmasked FP trap", value);
    fpu.mxcsr = value;
}
static void set_fpcr(u32 value) {
    if (value & ~(31u << 22))
        fail("unsupported FPCR control or enabled FP trap", value);
    fpu.fpcr = value;
}
static void set_fpsr(u32 value) {
    if (value & ~0xf800009fu)
        fail("unsupported FPSR bits", value);
    fpu.fpsr = value;
}
