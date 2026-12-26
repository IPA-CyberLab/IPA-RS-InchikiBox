// A64 register 31 is ZR unless the instruction explicitly permits SP.
static u64 zr(unsigned i) {
    return i == 31 ? 0 : reg[i];
}
static u64 shifted_value(u64 v, unsigned w, unsigned kind, unsigned amount) {
    unsigned bits = 8 * w;
    v &= mask(w);
    if (!amount)
        return v;
    if (kind == 0)
        return (v << amount) & mask(w);
    if (kind == 1)
        return v >> amount;
    if (kind == 2)
        return sext(v >> amount, bits - amount) & mask(w);
    return ((v >> amount) | (v << (bits - amount))) & mask(w);
}
static u64 arm_shift(u64 v, unsigned w, u32 op, int rotate) {
    unsigned kind = (op >> 22) & 3, amount = (op >> 10) & 63;
    if (amount >= 8 * w || (!rotate && kind == 3))
        fail("invalid A64 shift", op);
    return shifted_value(v, w, kind, amount);
}
#include "neon.h"
#include "armfloat.h"
#include "neonfloat.h"
static void step_arm(void) {
    if (pc & 3)
        fail("unaligned A64 PC", pc);
    const u8 *insn = cpu_access(pc, 4, X);
    if (!insn)
        return;
    u32 op = decode(insn, 4);
    u64 here = pc;
    pc += 4;
    if (op == 0xd43e0000) { // Windows __debugbreak, BRK #0xf000
        pending_trap = GuestBreakpoint;
        return;
    }
    unsigned d = op & 31, n = (op >> 5) & 31, m = (op >> 16) & 31, t = (op >> 10) & 31;
    unsigned w = op >> 31 ? 8 : 4;
    u64 a = zr(n), b = zr(m), result;
    int sp = 0;
    if ((op & 0x7e000000) == 0x1e000000 && arm_float(op, d, n, m))
        return;
    if ((op & 0xffffffc0) == 0xd53b4400) {
        if (d != 31)
            reg[d] = op & 32 ? fpu.fpsr : fpu.fpcr;
        return;
    }
    if ((op & 0xffffffc0) == 0xd51b4400) {
        if (op & 32)
            set_fpsr(zr(d));
        else
            set_fpcr(zr(d));
        return;
    }
    if ((op & 0x3f000000) == 0x18000000) { // LDR / LDRSW (literal), base is this PC.
        unsigned kind = op >> 30, bytes = kind == 1 ? 8 : 4;
        if (kind == 3)
            fail("unsupported A64 PRFM literal", op);
        const u8 *p = cpu_access(here + 4 * sext(op >> 5, 19), bytes, R);
        if (!p)
            return;
        u64 value = decode(p, bytes);
        if (d != 31)
            reg[d] = kind == 2 ? sext(value, 32) : value;
        return;
    }
    if (op == 0xd50320ffu || op == 0xd503201fu)
        return; // XPACLRI in the HINT space on a CPU without FEAT_PAuth, or NOP.
    if ((op & 0xfffff0ffu) == 0xd503305fu) {
        exclusive_bytes = 0; // CLREX
        return;
    }
    if ((op & 0xfffff0ffu) == 0xd50330bfu && (op & 0x300)) {
        // DMB. All reads and writes already occur in program order.
        return;
    }
    u32 atomic = op & 0x3ffffc00;
    if (atomic == 0x08dffc00 || atomic == 0x089ffc00 || atomic == 0x085f7c00 ||
        atomic == 0x085ffc00 || (op & 0x3fe07c00) == 0x08007c00) {
        unsigned bytes = 1u << (op >> 30);
        u64 addr = reg[n];
        if (addr % bytes || (n == 31 && (addr & 15)))
            fail("unaligned A64 atomic", addr);
        if (op & (1u << 22)) {
            const u8 *p = cpu_access(addr, bytes, R);
            if (!p)
                return;
            u64 value = decode(p, bytes);
            if (d != 31)
                reg[d] = value;
            if (atomic != 0x08dffc00) {
                reservation = addr;
                exclusive_bytes = bytes;
            }
        } else if (atomic == 0x089ffc00) {
            u8 *p = cpu_access(addr, bytes, W);
            if (!p)
                return;
            encode(p, bytes, zr(d));
        } else {
            if (m == d || (m == n && n != 31))
                fail("A64 exclusive register overlap", op);
            // A store to the shared section, including via another view or
            // process, invalidates the reservation before testing success.
            if (exclusive_bytes == bytes && reservation == addr && addr - VIEW_BASE < VIEW_SPAN &&
                !cpu_access(addr, bytes, R))
                return;
            int success = exclusive_bytes == bytes && reservation == addr;
            exclusive_bytes = 0;
            if (success) {
                u8 *p = cpu_access(addr, bytes, W);
                if (!p)
                    return;
                encode(p, bytes, zr(d));
            }
            if (m != 31)
                reg[m] = !success;
        }
        return;
    }
    if ((op & 0x3e000000) == 0x2c000000) {
        // SIMD pair. S/D loads clear the rest of each vector. For STNP
        // and LDNP the cache hint has no effect on the interpreter.
        unsigned mode = (op >> 23) & 3, bytes = 4u << (op >> 30);
        unsigned reading = (op >> 22) & 1;
        if (bytes > 16 || (reading && d == t))
            fail("invalid SIMD pair", op);
        if (n == 31 && (reg[n] & 15))
            fail("unaligned A64 SP", reg[n]);
        u64 next = reg[n] + bytes * sext(op >> 15, 7);
        u8 *p = cpu_access(mode == 1 ? reg[n] : next, 2 * bytes, reading ? R : W);
        if (!p)
            return;
        if (reading) {
            move_vector(vectors[d], p, bytes);
            move_vector(vectors[t], p + bytes, bytes);
            for (unsigned i = bytes; i < 16; i++)
                vectors[d][i] = vectors[t][i] = 0;
        } else {
            move_vector(p, vectors[d], bytes);
            move_vector(p + bytes, vectors[t], bytes);
        }
        if (mode & 1)
            reg[n] = next;
        return;
    }
    if (((op >> 25) & 7) == 7 || (op & 0x3e000000) == 0x3c000000) {
        if (neon_float(op, d, n, m))
            return;
        if (neon(op, d, n, m))
            return;
    }
    if ((op & 0x7c000000) == 0x14000000) {
        if (op >> 31)
            reg[30] = pc;
        pc = here + sext(op, 26) * 4;
        return;
    } else if ((op & 0xfffffc1f) == 0xd63f0000) {
        reg[30] = pc;
        pc = a;
        return;
    } else if ((op & 0xfffffc1f) == 0xd65f0000 || (op & 0xfffffc1f) == 0xd61f0000) {
        pc = a;
        return;
    } else if ((op & 0xff000010) == 0x54000000) {
        if (condition(op & 15))
            pc = here + sext(op >> 5, 19) * 4;
        return;
    } else if ((op & 0x7e000000) == 0x34000000) {
        if (!!(zr(d) & mask(w)) == ((op >> 24) & 1))
            pc = here + sext(op >> 5, 19) * 4;
        return;
    } else if ((op & 0x7e000000) == 0x36000000) {
        unsigned bit = ((op >> 19) & 31) | ((op >> 26) & 32);
        if (((zr(d) >> bit) & 1) == ((op >> 24) & 1))
            pc = here + sext(op >> 5, 14) * 4;
        return;
    } else if ((op & 0x1f000000) == 0x10000000) {
        u64 offset = sext((((op >> 5) & 0x7ffff) << 2) | ((op >> 29) & 3), 21);
        // ADR uses the address of this instruction. ADRP uses 4 KiB
        // pages regardless of the host's translation granule.
        result = op >> 31 ? (here & ~4095ul) + offset * 4096 : here + offset;
        w = 8;
    } else if ((op & 0x3f000000) == 0x39000000 || (op & 0x3f204c00) == 0x38204800 ||
               (op & 0x3f200000) == 0x38000000) {
        unsigned bytes = 1u << (op >> 30), kind = (op >> 22) & 3;
        if ((kind == 2 && bytes == 8) || (kind == 3 && bytes >= 4))
            fail("unsupported A64 load type", op);
        if (n == 31 && (reg[n] & 15))
            fail("unaligned A64 SP", reg[n]);
        u64 addr = reg[n], next = 0;
        unsigned writeback = 0;
        if (op & (1 << 24))
            addr += bytes * ((op >> 10) & 4095);
        else if (op & (1 << 21)) {
            // UXTW/LSL/SXTW/SXTX. S scales by the width of the transfer.
            if (!(op & 0x2000))
                b = op & 0x8000 ? sext(b, 32) : (u32)b;
            addr += b << ((op & 0x1000) ? op >> 30 : 0);
        } else {
            // Signed byte offset, post-indexed or pre-indexed.
            unsigned mode = (op >> 10) & 3;
            if (mode == 2)
                fail("unprivileged A64 transfer", op);
            next = addr + sext(op >> 12, 9);
            writeback = mode & 1;
            if (mode != 1)
                addr = next;
            if (writeback && n == d && n != 31)
                fail("A64 writeback overlap", op);
        }
        u8 *p = cpu_access(addr, bytes, kind ? R : W);
        if (!p)
            return;
        if (kind) {
            u64 x = decode(p, bytes);
            if (kind >= 2)
                x = sext(x, bytes * 8);
            if (d != 31)
                reg[d] = kind == 3 ? (u32)x : x;
        } else
            encode(p, bytes, zr(d));
        if (writeback)
            reg[n] = next;
        return;
    } else if ((op & 0x7e000000) == 0x28000000 && (op & 0x01800000)) {
        unsigned mode = (op >> 23) & 3;
        if (n == 31 && (reg[n] & 15))
            fail("unaligned A64 SP", reg[n]);
        if (mode != 2 && n != 31 && (n == d || n == t))
            fail("A64 pair writeback overlap", op);
        u64 next = reg[n] + w * sext(op >> 15, 7), addr = mode == 1 ? reg[n] : next;
        int reading = !!(op & (1 << 22));
        if (reading && d == t)
            fail("A64 pair register overlap", op);
        u8 *p = cpu_access(addr, 2 * w, reading ? R : W);
        if (!p)
            return;
        if (reading) {
            u64 lo = decode(p, w), hi = decode(p + w, w);
            if (d != 31)
                reg[d] = lo;
            if (t != 31)
                reg[t] = hi;
        } else {
            encode(p, w, zr(d));
            encode(p + w, w, zr(t));
        }
        if (mode != 2)
            reg[n] = next;
        return;
    } else if ((op & 0x1f800000) == 0x11000000 || (op & 0x1f200000) == 0x0b000000 ||
               (op & 0x1fe00000) == 0x0b200000) {
        int flags = (op >> 29) & 1;
        if (op & (1 << 28)) {
            a = reg[n];
            b = ((op >> 10) & 4095ul) << ((op & (1 << 22)) ? 12 : 0);
            sp = !flags;
        } else if (op & (1 << 21)) {
            a = reg[n];
            unsigned option = (op >> 13) & 7, shift = (op >> 10) & 7;
            if (shift > 4)
                fail("invalid A64 extended shift", op);
            unsigned bytes = 1u << (option & 3);
            b = (option & 4 ? sext(b, 8 * bytes) : b & mask(bytes)) << shift;
            sp = !flags;
        } else
            b = arm_shift(b, w, op, 0);
        result = arithmetic(a, b, w, (op >> 30) & 1, flags);
    } else if ((op & 0x1f800000) == 0x12800000) {
        unsigned shift = ((op >> 21) & 3) * 16, kind = (op >> 29) & 3;
        if (shift >= w * 8 || kind == 1)
            fail("invalid move-wide", op);
        result = ((op >> 5) & 65535ul) << shift;
        if (!kind)
            result = ~result;
        if (kind == 3)
            result |= zr(d) & ~(65535ul << shift);
    } else if ((op & 0x1f000000) == 0x0a000000) {
        b = arm_shift(b, w, op, 1);
        if (op & (1u << 21))
            b = ~b;
        unsigned kind = (op >> 29) & 3;
        result = kind == 1 ? a | b : kind == 2 ? a ^ b : a & b;
        if (kind == 3) {
            arithmetic(result, 0, w, 0, 1);
            carry = 0;
        }
    } else if ((op & 0x1f800000) == 0x12000000) {
        // N:~imms identifies the width of the repeated bit pattern.
        unsigned s = (op >> 10) & 63, size = ((op >> 16) & 64) | (63 ^ s);
        if (size < 2 || (w == 4 && size >= 64))
            fail("invalid logical immediate", op);
        unsigned element = 1u << (31 - __builtin_clz(size));
        s &= element - 1;
        if (s == element - 1)
            fail("invalid logical immediate", op);
        unsigned rotate = (op >> 16) & (element - 1);
        u64 bits = (1ul << (s + 1)) - 1;
        if (rotate)
            bits = ((bits >> rotate) | (bits << (element - rotate))) & (~0ul >> (64 - element));
        for (unsigned width = element; width < w * 8; width *= 2)
            bits |= bits << width;
        unsigned kind = (op >> 29) & 3;
        result = kind == 1 ? a | bits : kind == 2 ? a ^ bits : a & bits;
        if (kind == 3) {
            arithmetic(result, 0, w, 0, 1);
            carry = 0;
        }
        sp = kind != 3;
    } else if ((op & 0xfffffc00) == 0x1e270000 || (op & 0xfffffc00) == 0x9e670000) {
        encode(vectors[d], 8, a & mask(w));
        encode(vectors[d] + 8, 8, 0);
        return;
    } else if ((op & 0xfffffc00) == 0x9e660000 || (op & 0xfffffc00) == 0x1e260000) {
        result = decode(vectors[n], w);
    } else if ((op & 0x3fe00410) == 0x3a400000) {
        if (condition((op >> 12) & 15)) {
            arithmetic(a, (op & 0x800) ? m : b, w, (op >> 30) & 1, 1);
        } else {
            negative = !!(op & 8);
            zero = !!(op & 4);
            carry = !!(op & 2);
            overflow = op & 1;
        }
        return;
    } else if ((op & 0x7fe00c00) == 0x1a800000) {
        result = condition((op >> 12) & 15) ? a : b;
    } else if ((op & 0xffe00c00) == 0x1a800400)
        result = condition((op >> 12) & 15) ? a : b + 1;
    else if ((op & 0x7fe0f000) == 0x1ac02000)
        result = shifted_value(a, w, (op >> 10) & 3, b & (8 * w - 1));
    else if ((op & 0x7fe0f800) == 0x1ac00800) {
        // UDIV / SDIV. Work in unsigned magnitudes so MIN / -1 wraps
        // at guest width without using a trapping host signed divide.
        u64 sign = op & 0x400 ? 1ul << (w * 8 - 1) : 0;
        u64 x = (a & sign ? -a : a) & mask(w);
        u64 y = (b & sign ? -b : b) & mask(w);
        result = y ? x / y : 0;
        if ((a ^ b) & sign)
            result = -result;
    } else if ((op & 0x7fe00000) == 0x1b000000)
        result = zr(t) + ((op & 32768) ? -a * b : a * b);
    else if ((op & 0xffe0fc00) == 0x9ba07c00)
        result = (u64)(u32)a * (u32)b;
    else if ((op & 0x1f800000) == 0x13000000) {
        // SBFM, BFM and UBFM. A wrapping field takes the low source
        // bits and deposits them above a gap in the destination.
        unsigned r = (op >> 16) & 63, s = (op >> 10) & 63, bits = w * 8;
        unsigned kind = (op >> 29) & 3;
        if (kind == 3 || r >= bits || s >= bits || ((op >> 22) & 1) != (op >> 31))
            fail("invalid A64 bitfield", op);
        unsigned from = s >= r ? r : 0, to = s >= r ? 0 : bits - r;
        unsigned width = s + 1 - from;
        u64 field = ~0ul >> (64 - width);
        result = ((a >> from) & field) << to;
        if (kind == 0)
            result = sext(result, to + width);
        else if (kind == 1)
            result |= zr(d) & ~(field << to);
    } else
        fail("unsupported A64 instruction", op);
    if (d != 31 || sp)
        reg[d] = result & mask(w);
}
