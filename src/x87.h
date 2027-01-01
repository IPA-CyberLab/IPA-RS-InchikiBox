// 64-bit mode always transfers 16 XMM registers. REX.W selects only
// the pointer format. Validate the full operand before any state change.
static void fx_image(u64 addr, int restore, int wide) {
    int mode = restore ? R : W;
    if (addr & 15) {
        address_fault("unaligned x64 FXSAVE or FXRSTOR", addr, mode, 1);
        return;
    }
    u8 *p = resolve_address(addr, FxImageBytes, mode, 1);
    if (!p)
        return;
    if (restore) {
        if (!restore_fx_header(&fpu, p, wide))
            fail("unsupported FXRSTOR control, status or MXCSR", decode(p, 4) | decode(p + 24, 4)
                                                                                    << 32);
    } else
        save_fx_header(p, &fpu, wide);
    // Leave the reserved tail and the software area [464,512) untouched.
    for (unsigned i = 0; i < 16; i++)
        for (unsigned j = 0; j < 16; j++) {
            u8 *byte = p + 160 + 16 * i + j;
            if (restore)
                vectors[i][j] = *byte;
            else
                *byte = vectors[i][j];
        }
}
#include "x87stack.h"
static void x87_step(const X64Fetch *view, u64 start, unsigned op, unsigned byte, unsigned rex) {
    if (op == 0xdb && byte == 0xe2) { // FNCLEX
        fpu.status &= 0x7f00;
        return;
    }
    if (op == 0xdb && byte == 0xe3) { // FNINIT does not overwrite the physical register data.
        fpu.control = 0x37f;
        fpu.status = fpu.opcode = fpu.occupied = 0;
        fpu.ip = fpu.data = 0;
        return;
    }
    if (op == 0xdf && byte == 0xe0) {
        setreg(0, 2, fpu.status);
        return;
    }
    unsigned ext = (byte >> 3) & 7;
    int load_control = op == 0xd9 && ext == 5;
    if (byte >= 0xc0) {
        x87_register(start, op, byte);
        return;
    }
    if (!load_control && !((op == 0xd9 || op == 0xdd) && ext == 7)) {
        x87_memory(view, start, op, byte, rex);
        return;
    }
    Operand other = {0};
    modrm(view, byte, rex, &other);
    if (pending_trap)
        return;
    u8 *p = cpu_access(other.addr + (other.rip ? pc : 0), 2, load_control ? R : W);
    if (!p)
        return;
    if (load_control) {
        u16 value = decode(p, 2);
        if (!valid_x87_control(value))
            fail("unsupported x87 precision, reserved bits or unmasked trap", value);
        fpu.control = value;
    } else
        encode(p, 2, op == 0xd9 ? fpu.control : fpu.status);
}
