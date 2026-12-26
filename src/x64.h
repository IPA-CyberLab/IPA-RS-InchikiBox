static u64 fetch(unsigned n) {
    u64 x = decode(access_at(pc, n, X), n);
    pc += n;
    return x;
}
typedef struct {
    unsigned id;
    int memory, rip;
    u64 addr;
} Operand;
static Operand modrm(unsigned byte, unsigned rex) {
    unsigned mod = byte >> 6, rm = byte & 7, id = rm + 8 * (rex & 1);
    Operand dst = {id, mod != 3, 0, 0};
    if (mod == 3)
        return dst;
    if (rm == 4) {
        unsigned sib = fetch(1), index = ((sib >> 3) & 7) + 4 * (rex & 2);
        if (index != 4)
            dst.addr = reg[index] << (sib >> 6);
        rm = sib & 7;
        id = rm + 8 * (rex & 1);
    } else if (!mod && rm == 5)
        dst.rip = 1;
    if (mod || rm != 5)
        dst.addr += reg[id];
    if (mod == 1)
        dst.addr += sext(fetch(1), 8);
    if (mod == 2 || (!mod && rm == 5))
        dst.addr += sext(fetch(4), 32);
    return dst;
}
// Internal operands 16..19 are AH, CH, DH and BH. They do not alias
// SPL, BPL, SIL or DIL when even an otherwise empty REX is present.
static unsigned byte_reg(unsigned id, unsigned rex) {
    return !rex && id >= 4 ? id + 12 : id;
}
static u64 getreg(unsigned id, unsigned w) {
    return id >= 16 ? (reg[id - 16] >> 8) & 255 : reg[id] & mask(w);
}
static void setreg(unsigned id, unsigned w, u64 x) {
    if (id >= 16) {
        reg[id - 16] = (reg[id - 16] & ~0xff00ul) | ((x & 255) << 8);
        return;
    }
    reg[id] = (w < 4 ? (reg[id] & ~mask(w)) : 0) | (x & mask(w));
}
static void put(Operand dst, unsigned w, u64 x) {
    if (dst.memory)
        save(dst.addr, w, x);
    else
        setreg(dst.id, w, x);
}
static void push(u64 x) {
    reg[4] -= 8;
    save(reg[4], 8, x);
}
static void step_x64(void) {
    unsigned op = fetch(1), rex = 0;
    int gs = op == 0x65;
    if (gs)
        op = fetch(1);
    int word = op == 0x66;
    if (word)
        op = fetch(1);
    if (op >= 0x40 && op <= 0x4f) {
        rex = op;
        op = fetch(1);
    }
    unsigned w = (rex & 8) ? 8 : 4, id = (op & 7) + (rex & 1) * 8;
    if (gs && op != 0x8b && op != 0x89)
        fail("unsupported x64 GS operation", op);
    if (word && (rex & 8 || (op != 0x3d && op != 0x81 && op != 0x83 && op != 0x85 && op != 0x89 &&
                             op != 0x8b && op != 0x3b && op != 0x39 && op != 0xc7 && op != 0xf7 &&
                             op != 0xd1)))
        fail("unsupported x64 16-bit instruction", op);
    if (word)
        w = 2;
    if (op >= 0x50 && op <= 0x57) {
        push(reg[id]);
        return;
    }
    if (op >= 0x58 && op <= 0x5f) {
        u64 x = load(reg[4], 8);
        reg[4] += 8;
        reg[id] = x;
        return;
    }
    if (op >= 0xb0 && op <= 0xb7) {
        setreg(byte_reg(id, rex), 1, fetch(1));
        return;
    }
    if (op >= 0xb8 && op <= 0xbf) {
        reg[id] = fetch(w);
        return;
    }
    if (op == 0xc3) {
        pc = load(reg[4], 8);
        reg[4] += 8;
        return;
    }
    if (op == 0x0f)
        op = 256 + fetch(1);
    if ((op & ~15u) == 0x70 || (op & ~15u) == 0x180 || op == 0xeb || op == 0xe9 || op == 0xe8) {
        int short_form = op == 0xeb || (op & ~15u) == 0x70;
        u64 disp = short_form ? sext(fetch(1), 8) : sext(fetch(4), 32);
        if (op == 0xe8)
            push(pc);
        if (op == 0xeb || op == 0xe9 || op == 0xe8 || condition(op & 15))
            pc += disp;
        return;
    }
    if (op == 0x3d || op == 0x3c) {
        unsigned bytes = op == 0x3c ? 1 : w;
        u64 immediate = bytes <= 2 ? fetch(bytes) : sext(fetch(4), 32);
        arithmetic(reg[0], immediate, bytes, 1, 1);
        return;
    }
    if (op == 0xa8) {
        arithmetic(reg[0] & fetch(1), 0, 1, 0, 1);
        return;
    }
    // Reject system, unsupported SIMD, atomic and other unknown opcodes before operand access.
    if ((op & ~15u) != 0x190 && (op & ~15u) != 0x140) {
        switch (op) {
        case 0x01:
        case 0x03:
        case 0x29:
        case 0x2b:
        case 0x31:
        case 0x39:
        case 0x3a:
        case 0x3b:
        case 0x80:
        case 0x81:
        case 0x83:
        case 0x84:
        case 0x85:
        case 0x88:
        case 0x89:
        case 0x8a:
        case 0x8b:
        case 0x8d:
        case 0xc6:
        case 0xc7:
        case 0xd1:
        case 0x1ba:
        case 0xf7:
        case 0xfe:
        case 0xff:
        case 0x157:
        case 0x111:
        case 0x1b6:
        case 0x1b7:
            break;
        default:
            fail("unsupported x64 instruction", op);
        }
    }
    unsigned byte = fetch(1), ext = (byte >> 3) & 7, src = ext + 2 * (rex & 4);
    Operand dst = modrm(byte, rex);
    if (gs) {
        if (!dst.memory)
            fail("unsupported GS register form", op);
        dst.addr += TEB;
    }
    if (op == 0x157 || op == 0x111) {
        if (dst.rip)
            dst.addr += pc;
        if (op == 0x157 && dst.memory && dst.addr % 16)
            fail("unaligned XORPS", dst.addr);
        u8 *other = dst.memory ? access_at(dst.addr, 16, op == 0x157 ? R : W) : vectors[dst.id];
        for (unsigned i = 0; i < 16; i++) {
            if (op == 0x157)
                vectors[src][i] ^= other[i];
            else
                other[i] = vectors[src][i];
        }
        return;
    }
    int setcc = (op & ~15u) == 0x190;
    if (op == 0x3a || op == 0x80 || op == 0x84 || op == 0x88 || op == 0x8a || op == 0xc6 ||
        op == 0xfe || setcc)
        w = 1;
    if ((w == 1 || op == 0x1b6) && !dst.memory)
        dst.id = byte_reg(dst.id, rex);
    if (op == 0x3a || op == 0x84 || op == 0x88 || op == 0x8a)
        src = byte_reg(src, rex);
    if (op == 0xff && (ext == 2 || ext == 4))
        w = 8;
    u64 rhs = getreg(src, w);
    if (op == 0xc6)
        rhs = fetch(1);
    int group = op == 0x80 || op == 0x81 || op == 0x83;
    if (op == 0x80 || op == 0x83)
        rhs = sext(fetch(1), 8);
    if (op == 0x81 || op == 0xc7 || (op == 0xf7 && ext == 0))
        rhs = word ? fetch(2) : sext(fetch(4), 32);
    if (op == 0x1ba && ext == 4)
        rhs = fetch(1);
    if (dst.rip)
        dst.addr += pc;
    if (setcc) {
        put(dst, w, condition(op & 15));
        return;
    }
    if (op == 0x89 || op == 0x88 || ((op == 0xc6 || op == 0xc7) && !ext)) {
        put(dst, w, rhs);
        return;
    }
    if (op == 0x8d && dst.memory) {
        setreg(src, w, dst.addr);
        return;
    }
    unsigned width = op == 0x1b6 ? 1 : op == 0x1b7 ? 2 : w;
    u64 lhs = dst.memory ? load(dst.addr, width) : getreg(dst.id, width);
    if (op == 0xf7 && ext == 0) {
        arithmetic(lhs & rhs, 0, w, 0, 1);
        return;
    }
    if (op == 0x1ba && ext == 4) {
        carry = (lhs >> (rhs & (w * 8 - 1))) & 1;
        return;
    }
    if (op == 0xd1 && (ext == 4 || ext == 5 || ext == 7)) {
        u64 sign = 1ul << (w * 8 - 1);
        u64 value = ext == 4 ? lhs << 1 : (lhs >> 1) | (ext == 7 ? lhs & sign : 0);
        put(dst, w, arithmetic(value, 0, w, 0, 1));
        carry = ext == 4 ? !!(lhs & sign) : lhs & 1;
        overflow = ext == 4 ? (negative ^ carry) : ext == 5 && !!(lhs & sign);
        return;
    }
    if ((op & ~15u) == 0x140) {
        if (condition(op & 15))
            setreg(src, w, lhs);
        else if (w == 4)
            reg[src] = (u32)reg[src];
        return;
    }
    if (op == 0xff && ext == 4) {
        pc = lhs;
        return;
    }
    if (op == 0x8b || op == 0x8a || op == 0x1b6 || op == 0x1b7) {
        setreg(src, w, lhs);
        return;
    }
    if (op == 0xff && ext == 2) {
        push(pc);
        pc = lhs;
        return;
    }
    if ((op == 0xff || op == 0xfe) && ext <= 1) {
        int old = carry;
        put(dst, w, arithmetic(lhs, 1, w, ext, 1));
        carry = old;
        return;
    }
    if (op == 0xf7 && ext == 6 && w == 4) {
        u64 dividend = (reg[2] << 32) | (u32)reg[0];
        if (!lhs || dividend / lhs > 0xffffffff)
            fail("x64 divide exception", lhs);
        reg[0] = dividend / lhs;
        reg[2] = dividend % lhs;
        return;
    }
    if (op == 0x03 || op == 0x2b || op == 0x3a || op == 0x3b) {
        u64 x = lhs;
        lhs = rhs;
        rhs = x;
        dst = (Operand){src, 0, 0, 0};
    }
    unsigned kind;
    if (group)
        kind = ext;
    else
        switch (op) {
        case 0x01:
        case 0x03:
            kind = 0;
            break;
        case 0x84:
        case 0x85:
            kind = 4;
            break;
        case 0x29:
        case 0x2b:
            kind = 5;
            break;
        case 0x31:
            kind = 6;
            break;
        case 0x39:
        case 0x3a:
        case 0x3b:
            kind = 7;
            break;
        default:
            fail("unsupported x64 instruction", op);
        }
    u64 result;
    switch (kind) {
    case 0:
    case 5:
    case 7:
        result = arithmetic(lhs, rhs, w, kind != 0, 1);
        break;
    case 1:
    case 4:
    case 6:
        result = arithmetic(kind == 1 ? lhs | rhs : kind == 4 ? lhs & rhs : lhs ^ rhs, 0, w, 0, 1);
        break;
    default:
        fail("unsupported x64 ALU", kind);
    }
    if (kind != 7 && op != 0x84 && op != 0x85)
        put(dst, w, result);
}
