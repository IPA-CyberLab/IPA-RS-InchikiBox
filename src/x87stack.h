#include "extended.h"
static unsigned x87_top(void) {
    return (fpu.status >> 11) & 7;
}
static void x87_select(unsigned r) {
    fpu.status = (fpu.status & ~0x3800) | ((r & 7) << 11);
}
static void x87_note(u64 start, unsigned op, unsigned byte) {
    fpu.ip = start;
    fpu.opcode = ((op & 7) << 8) | byte;
    fpu.status &= ~X87C1;
}
static Extended x87_read(unsigned r) {
    if (!(fpu.occupied & (1u << r))) {
        fpu.status |= FpInvalid | X87Stack;
        return ext_indefinite;
    }
    return ext_read(fpu.st[r]);
}
static void x87_write(unsigned r, Extended x) {
    fpu.occupied |= 1u << r;
    ext_write(fpu.st[r], x);
}
static void x87_pop(void) {
    unsigned r = x87_top();
    fpu.occupied &= ~(1u << r);
    x87_select(r + 1);
}
static void x87_push(Extended x) {
    unsigned r = (x87_top() + 7) & 7;
    if (fpu.occupied & (1u << r)) {
        fpu.status |= FpInvalid | X87Stack | X87C1;
        x = ext_indefinite;
    }
    x87_select(r);
    x87_write(r, x);
}
#include "extmath.h"
// FXAM reads even the sign of an empty register. x87_read would raise a
// stack exception and replace its bits with the indefinite value.
static void x87_examine(unsigned top) {
    Extended x = ext_read(fpu.st[top]);
    unsigned code = 0; // unsupported encoding
    if (!(fpu.occupied & (1u << top)))
        code = 0x4100;
    else if (!(x.high & ExtInf))
        code = x.sig ? 0x4400 : 0x4000;
    else if (!ext_unsupported(x)) {
        if ((x.high & ExtInf) == ExtInf)
            code = ext_nan(x) ? 0x100 : 0x500;
        else
            code = 0x400;
    }
    fpu.status = (fpu.status & ~0x4700) | code | (x.high & 0x8000 ? X87C1 : 0);
}
// FLD constants have their own rounding rule. For the five irrational
// values store the lower neighbor in extended precision. Only log2(10)
// has the lower neighbor as its nearest value. Do not set PE or C1.
static Extended x87_constant(unsigned i) {
    static const Extended lower[] = {
        {EXT_INTEGER, ExtBias},
        {0xd49a784bcd1b8afeul, ExtBias + 1}, // log2(10)
        {0xb8aa3b295c17f0bbul, ExtBias},     // log2(e)
        {0xc90fdaa22168c234ul, ExtBias + 1}, // pi
        {0x9a209a84fbcff798ul, ExtBias - 2}, // log10(2)
        {0xb17217f7d1cf79abul, ExtBias - 1}, // ln(2)
        {0},
    };
    Extended value = lower[i];
    unsigned rc = (fpu.control >> 10) & 3;
    if (i && i < 6 && (rc == RoundUp || (rc == NearestEven && i != 1)))
        ++value.sig;
    return value;
}
static void x87_register(u64 start, unsigned op, unsigned byte) {
    unsigned top = x87_top(), r = (top + byte) & 7;
    x87_note(start, op, byte);
    if (x87_reg_math(op, byte, top, r))
        return;
    if (op == 0xd9 && byte >= 0xe8 && byte <= 0xee)
        x87_push(x87_constant(byte - 0xe8));
    else if (op == 0xd9 && (byte == 0xe0 || byte == 0xe1)) {
        int present = fpu.occupied & (1u << top);
        Extended value = x87_read(top);
        if (present)
            value.high = byte == 0xe0 ? value.high ^ 0x8000 : value.high & 0x7fff;
        x87_write(top, value);
    } else if (op == 0xd9 && (byte == 0xf6 || byte == 0xf7))
        x87_select(top + (byte == 0xf6 ? 7 : 1));
    else if (op == 0xd9 && byte == 0xe5)
        x87_examine(top);
    else if (op == 0xd9 && byte == 0xfa)
        x87_write(top, ext_square_root(x87_read(top)));
    else if (op == 0xd9 && byte == 0xfc)
        x87_write(top, ext_round_integral(x87_read(top)));
    else if (op == 0xd9 && byte < 0xc8)
        x87_push(x87_read(r));
    else if (op == 0xd9 && byte < 0xd0) {
        Extended a = x87_read(top), b = x87_read(r);
        x87_write(r, a);
        x87_write(top, b);
    } else if (op == 0xdd && byte < 0xc8)
        fpu.occupied &= ~(1u << r);
    else if (op == 0xdd && (byte & 0xf0) == 0xd0) {
        x87_write(r, x87_read(top));
        if (byte & 8)
            x87_pop();
    } else
        fail("unsupported x64 x87 register instruction", (op << 8) | byte);
}
static void x87_memory(const X64Fetch *view, u64 start, unsigned op, unsigned byte, unsigned rex) {
    unsigned ext = (byte >> 3) & 7;
    int math = !(op & 1);
    unsigned width = 0;
    int integer = 0, load_value = ext == 0 || ext == 5, pop = ext == 1 || ext == 3 || ext == 7;
    if (math) {
        integer = !!(op & 2);
        width = op == 0xdc ? 8 : op == 0xde ? 2 : 4;
        load_value = 1;
    } else if ((op == 0xd9 || op == 0xdd) && (ext == 0 || ext == 2 || ext == 3))
        width = op == 0xd9 ? 4 : 8;
    else if (op == 0xdb && (ext == 5 || ext == 7))
        width = 10;
    else {
        integer = 1;
        if ((op == 0xdb || op == 0xdf) && ext <= 3)
            width = op == 0xdb ? 4 : 2;
        else if ((op == 0xdf && (ext == 5 || ext == 7)) || (op == 0xdd && ext == 1))
            width = 8;
        else
            fail("unsupported x64 x87 memory instruction", (op << 8) | byte);
    }
    Operand other = {0};
    modrm(view, byte, rex, &other);
    if (pending_trap)
        return;
    u64 address = other.addr + (other.rip ? pc : 0);
    u8 *p = cpu_access(address, width, load_value ? R : W);
    if (!p)
        return;
    x87_note(start, op, byte);
    fpu.data = address;
    if (load_value) {
        if (width == 10)
            x87_push(ext_read(p));
        else {
            u64 bits = decode(p, width);
            Extended source = integer ? ext_integer(width, bits) : ext_float(width, bits);
            if (math)
                x87_math(ext, source, x87_top(), 0);
            else
                x87_push(source);
        }
        return;
    }
    Extended x = x87_read(x87_top());
    if (width == 10)
        ext_write(p, x);
    else
        encode(p, width, integer ? ext_to_integer(x, width, ext == 1) : ext_to_float(x, width));
    if (pop)
        x87_pop();
}
