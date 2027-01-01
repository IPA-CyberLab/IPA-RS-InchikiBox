#include "processor.h"
// Never run CPUID on the physical host. Leaf 7 is the highest basic
// leaf. Only subleaf zero reports the two scalar BMI extensions.
// Keep reserved results zero for unimplemented leaves and subleaves.
static void x64_cpuid(void) {
    u32 leaf = reg[0], a = 0, b = 0, c = 0, d = 0;
    // Intel SDM 21.1.3. Above either maximum, resolve the last basic
    // leaf with the original subleaf. Keep the software range empty.
    if ((leaf > 7 && leaf < 0x80000000u && (leaf >> 28) != 4) || leaf > 0x80000008u)
        leaf = 7;
    switch (leaf) {
    case 0: {
        static const u8 vendor[12] = "InchikiBoxVM";
        a = 7;
        b = decode(vendor, 4);
        d = decode(vendor + 4, 4);
        c = decode(vendor + 8, 4);
        break;
    }
    case 1:
        a = 6u << 8; // Family 6 matches GetSystemInfo.
        b = 1u << 16;
        c = (processor_feature(PfCx16) << 13) | (1u << 23); // POPCNT
        d = (processor_feature(PfTsc) << 4) | (processor_feature(PfPae) << 6) |
            (processor_feature(PfCx8) << 8) | (1u << 15) | // CMOV
            (processor_feature(PfSse) << 25) | (processor_feature(PfSse2) << 26);
        break;
    case 2:
        a = 1; // One query, no cache descriptors.
        break;
    case 4: {
        u32 index = reg[1];
        if (index < GuestCacheCount) {
            ProcessorCache cache = processor_caches[index];
            // One package, no SMT, one physical partition per cache.
            a = 3 - cache.kind | (cache.level << 5) | (1u << 8);
            b = (GuestLineBytes - 1) | ((cache.ways - 1) << 22);
            c = cache.sets - 1;
        }
        break;
    }
    case 7:
        if (!(u32)reg[1])
            b = (1u << 3) | (1u << 8); // BMI1 and BMI2
        break;
    case 0x80000000u:
        a = 0x80000008u;
        break;
    case 0x80000001u:
        c = 1; // LAHF and SAHF in 64-bit mode
        d = (processor_feature(PfNx) << 20) | (processor_feature(PfRdtscp) << 27) | (1u << 29);
        break;
    case 0x80000002u:
    case 0x80000003u:
    case 0x80000004u: {
        static const u8 brand[48] = "InchikiBox x64 Interpreter";
        const u8 *part = brand + 16 * (leaf - 0x80000002u);
        a = decode(part, 4);
        b = decode(part + 4, 4);
        c = decode(part + 8, 4);
        d = decode(part + 12, 4);
        break;
    }
    case 0x80000007u:
        d = processor_feature(PfTsc) << 8; // invariant rate
        break;
    case 0x80000008u:
        a = (48u << 8) | 36u;
        break;
    }
    // Writes to the four 32-bit destinations zero-extend into the GPRs.
    reg[0] = a;
    reg[3] = b;
    reg[1] = c;
    reg[2] = d;
}
// Check execute permission once for the common case. This view is local
// to one step. Never carry host pointers, contents or permissions through
// a yield, guest call, module replacement or a second instruction.
typedef struct {
    u64 start;
    const u8 *bytes;
} X64Fetch;
enum { X64Span = 15 };
static inline const u8 *x64_fetch(const X64Fetch *view, u64 addr, unsigned n) {
    u64 off = addr - view->start;
    if (view->bytes && off < X64Span && n <= X64Span - off)
        return view->bytes + off;
    return cpu_access(addr, n, X);
}
// An instruction may straddle a page boundary. Fetch only bytes actually
// used by its encoding, and stop the decoder before using a missing byte.
#define FETCH(size)                                                                                \
    ({                                                                                             \
        unsigned amount = (size);                                                                  \
        const u8 *ptr = x64_fetch(view, pc, amount);                                               \
        if (!ptr)                                                                                  \
            return;                                                                                \
        pc += amount;                                                                              \
        decode(ptr, amount);                                                                       \
    })
typedef struct {
    unsigned id;
    int memory, rip;
    u64 addr;
} Operand;
static void modrm(const X64Fetch *view, unsigned byte, unsigned rex, Operand *out) {
    unsigned mod = byte >> 6, rm = byte & 7, id = rm + 8 * (rex & 1);
    Operand dst = {id, mod != 3, 0, 0};
    if (mod == 3) {
        *out = dst;
        return;
    }
    if (rm == 4) {
        unsigned sib = FETCH(1), index = ((sib >> 3) & 7) + 4 * (rex & 2);
        if (index != 4)
            dst.addr = reg[index] << (sib >> 6);
        rm = sib & 7;
        id = rm + 8 * (rex & 1);
    } else if (!mod && rm == 5)
        dst.rip = 1;
    if (mod || rm != 5)
        dst.addr += reg[id];
    if (mod == 1)
        dst.addr += sext(FETCH(1), 8);
    if (mod == 2 || (!mod && rm == 5))
        dst.addr += sext(FETCH(4), 32);
    *out = dst;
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
    if (dst.memory) {
        u8 *p = cpu_access(dst.addr, w, W);
        if (p)
            encode(p, w, x);
    } else
        setreg(dst.id, w, x);
}
static int push(u64 x) {
    u8 *p = cpu_access(reg[4] - 8, 8, W);
    if (!p)
        return 0;
    encode(p, 8, x);
    reg[4] -= 8;
    return 1;
}
// The three ALU opcode bits have the same meaning in register/memory,
// accumulator-immediate, and group-1 immediate instructions.
static u64 x64_alu(unsigned kind, u64 lhs, u64 rhs, unsigned w) {
    switch (kind) {
    case 0:
    case 5:
    case 7:
        return arithmetic(lhs, rhs, w, kind != 0, 1);
    case 1:
    case 4:
    case 6:
        return arithmetic(kind == 1 ? lhs | rhs : kind == 4 ? lhs & rhs : lhs ^ rhs, 0, w, 0, 1);
    case 2:
    case 3:
        return with_carry(lhs, rhs, w, kind == 3, 1);
    default:
        fail("unsupported x64 ALU", kind);
    }
}
// Group 2. Count masking happens before the carry-ring reduction.
// Single-bit steps avoid undefined host shifts at and beyond operand width.
static u64 x64_shift(unsigned kind, u64 value, unsigned w, unsigned input) {
    if (kind == 6)
        fail("reserved x64 shift", kind);
    unsigned count = input & (w == 8 ? 63 : 31);
    if (!count)
        return value;
    unsigned steps = (kind == 2 || kind == 3) ? count % (w * 8 + 1) : count;
    u64 sign = 1ul << (w * 8 - 1), m = mask(w);
    int before = !!(value & sign), next = carry;
    for (unsigned i = 0; i < steps; i++) {
        if (!(kind & 1)) {
            int bit = !!(value & sign);
            value = ((value << 1) & m) | (kind == 0 ? bit : kind == 2 ? next : 0);
            next = bit;
        } else {
            int bit = value & 1;
            int high = kind == 1 ? bit : kind == 3 ? next : kind == 7 && !!(value & sign);
            value = (value >> 1) | (high ? sign : 0);
            next = bit;
        }
    }
    if (kind >= 4) {
        int previous = overflow;
        arithmetic(value, 0, w, 0, 1);
        overflow = previous;
    }
    carry = next;
    if (count == 1) {
        int top = !!(value & sign);
        if (!(kind & 1))
            overflow = top ^ carry;
        else if (kind < 4)
            overflow = top ^ !!(value & (sign >> 1));
        else
            overflow = kind == 5 && before;
    }
    return value;
}
static int double_shift_opcode(unsigned op) {
    return (op & ~9u) == 0x1a4; // 0F A4/A5 and 0F AC/AD
}
// The count is masked before selecting bits. A 16-bit count above
// the width has no architecturally defined result. Use a rotation of
// the concatenated words there, leaving flags with no specified value.
static u64 x64_double_shift(int right, u64 dst, u64 source, unsigned w, unsigned raw) {
    unsigned bits = 8 * w, count = raw & (w == 8 ? 63 : 31);
    if (!count)
        return dst;
    unsigned n = count;
    if (n > bits) {
        u64 temp = dst;
        dst = source;
        source = temp;
        n -= bits;
    }
    u64 value = right ? (dst >> n) | (source << (bits - n)) : (dst << n) | (source >> (bits - n));
    value &= mask(w);
    if (count <= bits) {
        carry = (dst >> (right ? n - 1 : bits - n)) & 1;
        negative = value >> (bits - 1);
        zero = !value;
        parity = !__builtin_parity((u8)value);
        if (count == 1)
            overflow = negative ^ (dst >> (bits - 1));
    }
    return value;
}
// Group 3 uses AX for byte operations and DX:AX (or wider) otherwise.
static void x64_pair(unsigned w, u64 high, u64 low) {
    if (w == 1)
        setreg(0, 2, (high << 8) | (low & 255));
    else {
        setreg(0, w, low);
        setreg(2, w, high);
    }
}
static void x64_product(unsigned w, int sign, u64 factor) {
    u64 x = getreg(0, w);
    unsigned bits = 8 * w;
    unsigned __int128 product;
    if (sign) {
        __int128 p = (__int128)(long)sext(x, bits) * (long)sext(factor, bits);
        carry = overflow = p != (long)sext((u64)p, bits);
        product = p;
    } else {
        product = (unsigned __int128)x * factor;
        carry = overflow = !!(product >> bits);
    }
    x64_pair(w, product >> bits, product);
}
static void x64_divide(unsigned w, int sign, u64 divisor) {
    unsigned bits = 8 * w;
    u64 m = mask(w), top = 1ul << (bits - 1);
    u64 low = getreg(0, w), high = getreg(w == 1 ? 16 : 2, w);
    int neg = sign && (high & top), inverse = sign && (divisor & top);
    if (neg) {
        high = (~high + !low) & m;
        low = -low & m;
    }
    if (inverse)
        divisor = -divisor & m;
    if (high >= divisor)
        goto fault; // Includes zero. Do not change any guest registers on #DE.
    u64 q, r;
    if (!high || w < 8) {
        u64 dividend = high ? (high << bits) | low : low;
        q = dividend / divisor;
        r = dividend % divisor;
    } else {
        // No implicit host runtime for a 128-bit divide. The invariant
        // r < divisor bounds the partial dividend to 65 bits.
        q = 0;
        r = high;
        for (unsigned i = 64; i--;) {
            int carry_out = r >> 63;
            r = (r << 1) | ((low >> i) & 1);
            if (carry_out || r >= divisor) {
                r -= divisor;
                q |= 1ul << i;
            }
        }
    }
    if (sign && q > top - (neg == inverse))
        goto fault;
    x64_pair(w, neg ? -r : r, neg != inverse ? -q : q);
    return;
fault:
    pending_trap = GuestDivide;
}
#include "x87.h"
#include "sse.h"
#include "bmi.h"
static void x64_nop(const X64Fetch *view, unsigned rex) {
    unsigned byte = FETCH(1);
    if (byte & 0x38)
        fail("unsupported extended nop", byte);
    Operand ignored;
    modrm(view, byte, rex, &ignored); // consume displacement, never read the operand
}
static int bit_string(unsigned op) {
    // BT, BTS, BTR and BTC with a register or immediate bit index.
    return (op & ~0x18u) == 0x1a3 || op == 0x1ba;
}
static int x64_exchange(unsigned op) {
    return op == 0x86 || op == 0x87 || (op & ~1u) == 0x1b0 || (op & ~1u) == 0x1c0;
}
// The entire pair is covered by one access check and one broker grant.
// Write permission is required even when the comparison fails.
static void x64_cmpxchg_pair(Operand dst, unsigned ext, unsigned width) {
    if (ext != 1 || !dst.memory || (width != 4 && width != 8))
        fail("unsupported x64 0F C7 operand", ext);
    if (width == 8 && (dst.addr & 15))
        fail("unaligned x64 CMPXCHG16B", dst.addr);
    u8 *p = cpu_access(dst.addr, width * 2, R | W);
    if (!p)
        return;
    u64 low = decode(p, width), high = decode(p + width, width);
    zero = low == getreg(0, width) && high == getreg(2, width);
    if (zero) {
        encode(p, width, reg[3]);
        encode(p + width, width, reg[1]);
    } else {
        setreg(0, width, low);
        setreg(2, width, high);
    }
}
// All three instruction families consume a single r/m source, with no
// immediate after the displacement. Do not modify the destination on #PF.
static int x64_read_source(const X64Fetch *view, unsigned byte, unsigned rex, unsigned width,
                           unsigned *target, u64 *value) {
    *target = ((byte >> 3) & 7) + 2 * (rex & 4);
    Operand source = {0};
    modrm(view, byte, rex, &source);
    if (pending_trap)
        return 0;
    if (source.memory) {
        const u8 *p = cpu_access(source.addr + (source.rip ? pc : 0), width, R);
        if (!p)
            return 0;
        *value = decode(p, width);
    } else
        *value = getreg(width == 1 ? byte_reg(source.id, rex) : source.id, width);
    return 1;
}
static void x64_crc(const X64Fetch *view, unsigned rex, int word) {
    unsigned op = FETCH(1), target;
    if (op != 0xf0 && op != 0xf1)
        fail("unsupported x64 F2 0F 38 opcode", op);
    unsigned bytes = op == 0xf0 ? 1 : (rex & 8) ? 8 : word ? 2 : 4;
    u64 value;
    if (x64_read_source(view, FETCH(1), rex, bytes, &target, &value))
        reg[target] = cpu_crc((u32)reg[target], value, bytes, 1);
}
static void x64_scan(const X64Fetch *view, unsigned opcode, unsigned rex, unsigned width,
                     int count) {
    unsigned target, result;
    u64 x;
    if (!x64_read_source(view, FETCH(1), rex, width, &target, &x))
        return;
    if (opcode == 0xb8) { // POPCNT
        result = __builtin_popcountll(x);
        zero = !x;
        carry = negative = overflow = parity = auxiliary = 0;
    } else if (count) { // TZCNT, LZCNT
        result = opcode == 0xbd ? leading_zeros(x, width)
                 : x            ? (unsigned)__builtin_ctzll(x)
                                : 8 * width;
        carry = !x;
        zero = !result;
    } else { // BSF, BSR
        zero = !x;
        if (!x)
            return; // destination undefined, retain its previous contents
        result = opcode == 0xbd ? 63 - __builtin_clzll(x) : __builtin_ctzll(x);
    }
    setreg(target, width, result);
}
// Retire one string element per instruction debit. Re-fetch the prefixes
// after a scheduler handoff, including when RCX is much larger than a slice.
static void x64_string(u64 start, unsigned op, unsigned width, int rep, int repne) {
    unsigned kind = op & ~1u;
    int compare = kind == 0xa6 || kind == 0xae;
    int source = kind == 0xa4 || kind == 0xa6 || kind == 0xac;
    int destination = kind != 0xac;
    int repeat = rep || repne;
    if (repne && !compare)
        fail("unsupported x64 REPNE string", op);
    if (repeat && !reg[1])
        return;
    u64 x = getreg(0, width), y = 0;
    if (source) {
        const u8 *p = cpu_access(reg[6], width, R);
        if (!p)
            return;
        x = decode(p, width);
        // MOVS and CMPS have separate, non-atomic memory operands. Release
        // the first broker grant before requesting a possibly unrelated view.
        if (destination && reg[6] - VIEW_BASE < VIEW_SPAN && reg[7] - VIEW_BASE < VIEW_SPAN)
            view_end();
    }
    if (destination) {
        u8 *p = cpu_access(reg[7], width, compare ? R : W);
        if (!p)
            return;
        if (compare)
            y = decode(p, width);
        else
            encode(p, width, x);
    } else
        setreg(0, width, x);
    u64 step = direction_flag ? -(u64)width : width;
    if (source)
        reg[6] += step;
    if (destination)
        reg[7] += step;
    // REPE/REPNE restore entry flags if an element faults. Publish the
    // comparison only when the instruction has actually finished.
    if (repeat && --reg[1] && (!compare || (rep ? x == y : x != y)))
        pc = start;
    else if (compare)
        arithmetic(x, y, width, 1, 1);
}
static void step_x64(void) {
    u64 start_pc = pc;
    X64Fetch window = {pc, image_fetch(pc, X64Span)};
    const X64Fetch *view = &window;
    unsigned op = FETCH(1), rex = 0;
    if (op == 0xcd) {
        unsigned vector = FETCH(1);
        if (vector != 0x29)
            fail("unsupported x64 interrupt", vector);
        pending_trap = GuestFailFast;
        return;
    }
    if (op == 0xcc) {
        pending_trap = GuestBreakpoint;
        return;
    }
    int locked = op == 0xf0, rep = op == 0xf3, repne = op == 0xf2;
    if (locked || rep || repne)
        op = FETCH(1);
    int gs = op == 0x65;
    if (gs)
        op = FETCH(1);
    if (op == 0xc4 && !rep && !repne && !locked) {
        x64_bmi(view, gs);
        return;
    }
    int word = op == 0x66;
    if (word)
        op = FETCH(1);
    if (word && !locked && !gs && !rep && !repne && (op == 0xf3 || op == 0xf2)) {
        rep = op == 0xf3;
        repne = op == 0xf2;
        op = FETCH(1);
    }
    if (word && !gs && !locked && !rep && !repne && op == 0xf0) {
        locked = 1; // 66 F0 and F0 66 are both used for word operations.
        op = FETCH(1);
    }
    // Extended alignment NOPs can carry repeated operand-size prefixes
    // and a CS override. Keep other opcodes outside this limited grammar.
    if (!locked && !rep && !repne && !gs && (op == 0x2e || (word && op == 0x66))) {
        u64 start = pc - 1 - word;
        while (op == 0x66) {
            if (pc - start >= 15)
                fail("overlong x64 padding", pc - start);
            op = FETCH(1);
        }
        if (op == 0x2e)
            op = FETCH(1);
        if (op == 0x0f) {
            unsigned ext = FETCH(1);
            if (ext != 0x1f)
                fail("unsupported x64 padding opcode", ext);
            x64_nop(view, 0);
        } else if (op != 0x90)
            fail("unsupported x64 padding opcode", op);
        if (pc - start > 15)
            fail("overlong x64 padding", pc - start);
        return;
    }
    if (op >= 0x40 && op <= 0x4f) {
        rex = op;
        op = FETCH(1);
    }
    unsigned w = (rex & 8) ? 8 : 4, id = (op & 7) + (rex & 1) * 8;
    int direct = op < 64 && (op & 7) < 6;
    int alu_store = direct && (op & 7) < 2 && (op >> 3) != 7;
    if (locked &&
        (gs || (!alu_store && op != 0x0f && op != 0x80 && op != 0x81 && op != 0x83 && op != 0x86 &&
                op != 0x87 && op != 0xf6 && op != 0xf7 && op != 0xfe && op != 0xff)))
        fail("unsupported x64 LOCK opcode", op);
    if (!gs && ((op >= 0xa4 && op <= 0xa7) || (op >= 0xaa && op <= 0xaf))) {
        unsigned width = !(op & 1) ? 1 : word && !(rex & 8) ? 2 : w;
        x64_string(start_pc, op, width, rep, repne);
        return;
    }
    if (rep && op == 0x90 && !word && !gs && !rex)
        return; // PAUSE
    if (!rep && !repne && !gs && op >= 0x90 && op <= 0x97) {
        if (id) { // 90 without REX.B preserves even the upper half of RAX.
            unsigned width = word && !(rex & 8) ? 2 : w;
            u64 old = getreg(0, width);
            setreg(0, width, getreg(id, width));
            setreg(id, width, old);
        }
        return;
    }
    if (rep && op == 0xc3 && !word && !gs && !rex)
        rep = 0; // REP RET is a single near return.
    if ((rep || repne) && (op != 0x0f || gs))
        fail("unsupported x64 REP opcode", op);
    if (!gs && (word || rep || repne) && op == 0x0f) {
        unsigned second = FETCH(1);
        if (repne && second == 0x38) {
            x64_crc(view, rex, word);
            return;
        }
        if (word && repne)
            fail("unsupported x64 word REPNE extension", second);
        int exchange = second == 0xb1 || second == 0xc1;
        if (locked && !bit_string(0x100 + second) && !exchange)
            fail("unsupported x64 LOCK extension", second);
        if (!repne && ((second == 0xb8 && rep) || second == 0xbc || second == 0xbd)) {
            x64_scan(view, second, rex, word && !(rex & 8) ? 2 : w, rep);
            return;
        }
        if (word && rep)
            fail("unsupported x64 word REP extension", second);
        if (word && second == 0x1f) {
            x64_nop(view, rex);
            return;
        }
        if (word &&
            (bit_string(0x100 + second) || double_shift_opcode(0x100 + second) || exchange)) {
            word = !(rex & 8);
            op = 0x100 + second;
        } else if (word && (second == 0xaf || second == 0xbe || second == 0xb6))
            op = 0x100 + second;
        else {
            sse(view, second, word ? 0x66 : repne ? 0xf2 : 0xf3, rex);
            return;
        }
    }
    if (gs && op != 0x8b && op != 0x89)
        fail("unsupported x64 GS operation", op);
    if (op == 0x9c || op == 0x9d) {
        unsigned width = word ? 2 : 8;
        if (op == 0x9c) {
            u8 *p = cpu_access(reg[4] - width, width, W);
            if (p) {
                encode(p, width, x64_status());
                reg[4] -= width;
            }
        } else {
            const u8 *p = cpu_access(reg[4], width, R);
            if (!p)
                return;
            u32 bits = decode(p, width);
            // CPL 3 cannot change IOPL or IF. TF, NT, AC and ID require
            // unsupported trap, alignment or processor state.
            if (bits & 0x244100u)
                fail("unsupported x64 POPF control", bits);
            set_x64_status(bits);
            reg[4] += width;
        }
        return;
    }
    if (op == 0x9e || op == 0x9f) {
        if (op == 0x9e)
            set_x64_status((x64_status() & ~255u) | getreg(16, 1));
        else
            setreg(16, 1, x64_status());
        return;
    }
    if (op == 0xf5 || op == 0xf8 || op == 0xf9) {
        carry = op == 0xf5 ? !carry : op & 1;
        return;
    }
    if (op == 0xfc || op == 0xfd) {
        direction_flag = op & 1;
        return;
    }
    if (op == 0x6a || op == 0x68) {
        unsigned width = word ? 2 : 8;
        unsigned bytes = op == 0x6a ? 1 : word ? 2 : 4;
        u64 value = sext(FETCH(bytes), bytes * 8);
        u8 *p = cpu_access(reg[4] - width, width, W);
        if (p) {
            encode(p, width, value);
            reg[4] -= width;
        }
        return;
    }
    // Accumulator-immediate TEST and ALU forms share the same widths.
    // A byte opcode ignores 66h. For a wider opcode REX.W takes precedence.
    if ((direct && (op & 7) >= 4) || op == 0xa8 || op == 0xa9) {
        unsigned width = !(op & 1) ? 1 : word && !(rex & 8) ? 2 : w;
        u64 imm = width <= 2 ? FETCH(width) : sext(FETCH(4), 32);
        unsigned kind = direct ? op >> 3 : 4;
        u64 result = x64_alu(kind, reg[0], imm, width);
        if (direct && kind != 7)
            setreg(0, width, result);
        return;
    }
    // FF /0 and /1 have a 16-bit form. REX.W overrides 66h for
    // these arithmetic forms. Reject the other FF extensions below.
    if (word && op != 0xff && op != 0x8c &&
        (rex & 8 ||
         (!direct && op != 0x81 && op != 0x83 && op != 0x85 && op != 0x89 && op != 0x8b &&
          op != 0xc7 && op != 0xf7 && op != 0xd1 && op != 0xc1 && op != 0xd3 && op != 0x6b &&
          op != 0x69 && op != 0x1af && op != 0x98 && op != 0x99 && op != 0x1be && op != 0x1b6 &&
          op != 0x63 && !bit_string(op) && !double_shift_opcode(op) && op != 0x87 && op != 0x1b1 &&
          op != 0x1c1 && (op < 0xb8 || op > 0xbf))))
        fail("unsupported x64 16-bit instruction", op);
    if (word && !(rex & 8))
        w = 2;
    if (op == 0x98 || op == 0x99) {
        if (op == 0x98)
            setreg(0, w, sext(getreg(0, w / 2), w * 4));
        else
            setreg(2, w, -(u64) !!(reg[0] & (1ul << (8 * w - 1))));
        return;
    }
    if (op >= 0x50 && op <= 0x57) {
        push(reg[id]);
        return;
    }
    if (op >= 0x58 && op <= 0x5f) {
        const u8 *p = cpu_access(reg[4], 8, R);
        if (!p)
            return;
        u64 x = decode(p, 8);
        reg[4] += 8;
        reg[id] = x;
        return;
    }
    if (op >= 0xb0 && op <= 0xb7) {
        setreg(byte_reg(id, rex), 1, FETCH(1));
        return;
    }
    if (op >= 0xb8 && op <= 0xbf) {
        setreg(id, w, FETCH(w));
        return;
    }
    if (op == 0xc2 || op == 0xc3) {
        // The immediate counts additional bytes, not stack slots. Fetch it
        // before accessing the stack and commit neither change on a read fault.
        unsigned extra = op == 0xc2 ? FETCH(2) : 0;
        const u8 *p = cpu_access(reg[4], 8, R);
        if (!p)
            return;
        pc = decode(p, 8);
        reg[4] += 8 + extra;
        return;
    }
    if (op == 0x0f)
        op = 256 + FETCH(1);
    if (op == 0x9b) // FWAIT. All accepted x87 states mask traps and have no pending exception.
        return;
    if (op >= 0xd8 && op <= 0xdf) {
        unsigned byte = FETCH(1);
        x87_step(view, start_pc, op, byte, rex);
        return;
    }
    if (op == 0x10b) { // UD2 has no ModR/M or immediate operand.
        pending_trap = GuestIllegal;
        return;
    }
    if (locked && op >= 256 && op != 0x1c7 && !x64_exchange(op) && !bit_string(op))
        fail("unsupported x64 LOCK extension", op);
    if (op == 0x1a2) {
        x64_cpuid();
        return;
    }
    if (op == 0x131 || op == 0x101) {
        if (op == 0x101) {
            unsigned third = FETCH(1);
            if (third != 0xf9)
                fail("unsupported x64 0F 01 opcode", third);
        }
        u64 ticks = cpu_ticks();
        reg[0] = (u32)ticks;
        reg[2] = ticks >> 32;
        if (op == 0x101)
            reg[1] = 0; // RDTSCP returns the sole virtual processor's TSC_AUX.
        return;
    }
    if (op == 0x1bc || op == 0x1bd) {
        x64_scan(view, op - 256, rex, w, 0);
        return;
    }
    if ((op & ~7u) == 0x1c8) {
        unsigned r = (op & 7) + 8 * (rex & 1);
        reg[r] = w == 8 ? __builtin_bswap64(reg[r]) : __builtin_bswap32((u32)reg[r]);
        return;
    }
    if (op == 0x11f) {
        x64_nop(view, rex);
        return;
    }
    if (op == 0x1ae) {
        unsigned fence = FETCH(1);
        if (fence != 0xe8 && fence != 0xf0 && fence != 0xf8)
            sse_control(view, fence, rex);
        // LFENCE/MFENCE/SFENCE: every memory operation has already retired.
        return;
    }
    if (op == 0x110 || op == 0x111 || op == 0x114 || op == 0x115 || op == 0x128 || op == 0x129 ||
        op == 0x150 || (op >= 0x154 && op <= 0x157) || op == 0x1c6 ||
        (op >= 256 && sse_float_opcode(op - 256, 0))) {
        sse(view, op - 256, 0, rex);
        return;
    }
    if ((op & ~15u) == 0x70 || (op & ~15u) == 0x180 || op == 0xeb || op == 0xe9 || op == 0xe8) {
        int short_form = op == 0xeb || (op & ~15u) == 0x70;
        u64 disp = short_form ? sext(FETCH(1), 8) : sext(FETCH(4), 32);
        if (op == 0xe8 && !push(pc))
            return;
        if (op == 0xeb || op == 0xe9 || op == 0xe8 || condition(op & 15))
            pc += disp;
        return;
    }
    // Reject system, unsupported SIMD, atomic and other unknown opcodes before operand access.
    if (!direct && (op & ~15u) != 0x190 && (op & ~15u) != 0x140) {
        switch (op) {
        case 0x69:
        case 0x6b:
        case 0x1af:
        case 0x80:
        case 0x81:
        case 0x83:
        case 0x84:
        case 0x85:
        case 0x88:
        case 0x89:
        case 0x8a:
        case 0x8b:
        case 0x8c:
        case 0x8d:
        case 0xc6:
        case 0xc7:
        case 0xc0:
        case 0xc1:
        case 0xd0:
        case 0xd1:
        case 0xd2:
        case 0xd3:
        case 0x1a4:
        case 0x1a5:
        case 0x1ac:
        case 0x1ad:
        case 0x1a3:
        case 0x1ab:
        case 0x1b3:
        case 0x1bb:
        case 0x1ba:
        case 0xf6:
        case 0xf7:
        case 0xfe:
        case 0xff:
        case 0x86:
        case 0x87:
        case 0x1b0:
        case 0x1b1:
        case 0x1c0:
        case 0x1c1:
        case 0x1c7:
        case 0x1b6:
        case 0x1b7:
        case 0x1be:
        case 0x1bf:
        case 0x63:
            break;
        default:
            fail("unsupported x64 instruction", op);
        }
    }
    unsigned byte = FETCH(1), ext = (byte >> 3) & 7, src = ext + 2 * (rex & 4);
    if (word && op == 0xff && ext > 1)
        fail("unsupported x64 FF word extension", ext);
    Operand dst = {0};
    modrm(view, byte, rex, &dst);
    if (pending_trap)
        return;
    if (gs) {
        if (!dst.memory)
            fail("unsupported GS register form", op);
        dst.addr += TEB;
    }
    unsigned bit = op == 0x1ba ? ext : (op >> 3) & 7;
    int modifying_bit = bit_string(op) && bit > 4;
    if (locked && (!dst.memory || (bit_string(op) && !modifying_bit) ||
                   ((op == 0xff || op == 0xfe) && ext > 1) ||
                   ((op == 0xf6 || op == 0xf7) && ext != 2 && ext != 3) ||
                   ((op == 0x80 || op == 0x81 || op == 0x83) && ext == 7)))
        fail("invalid x64 LOCK target", op);
    int setcc = (op & ~15u) == 0x190;
    int byte_exchange = x64_exchange(op) && !(op & 1);
    if (byte_exchange || (direct && !(op & 1)) || op == 0x80 || op == 0x84 || op == 0x88 ||
        op == 0x8a || op == 0xc6 || op == 0xd0 || op == 0xd2 || op == 0xc0 || op == 0xfe ||
        op == 0xf6 || setcc)
        w = 1;
    if ((w == 1 || op == 0x1b6 || op == 0x1be) && !dst.memory)
        dst.id = byte_reg(dst.id, rex);
    if (byte_exchange || (direct && !(op & 1)) || op == 0x84 || op == 0x88 || op == 0x8a)
        src = byte_reg(src, rex);
    if (op == 0xff && (ext == 2 || ext == 4))
        w = 8;
    u64 rhs = getreg(src, w);
    if (op == 0xc6 || op == 0xc0 || op == 0xc1 || (op == 0xf6 && !ext))
        rhs = FETCH(1);
    int group = op == 0x80 || op == 0x81 || op == 0x83;
    if (op == 0x80 || op == 0x83 || op == 0x6b)
        rhs = sext(FETCH(1), 8);
    if (op == 0x81 || op == 0x69 || op == 0xc7 || (op == 0xf7 && ext == 0))
        rhs = word ? FETCH(2) : sext(FETCH(4), 32);
    if (op == 0x1ba) {
        if (ext < 4)
            fail("unsupported x64 bit operation", ext);
        rhs = FETCH(1);
    }
    unsigned double_count = 0;
    if (double_shift_opcode(op))
        double_count = (op & 1) ? (u8)reg[1] : FETCH(1);
    if (dst.rip)
        dst.addr += pc;
    if (op == 0x8c) {
        // A read of the same guest CS selector as CaptureContext.
        // Only register destinations can widen, even with REX.W.
        if (src != 1)
            fail("unsupported x64 segment selector", src);
        put(dst, dst.memory ? 2 : w, X64UserCs);
        return;
    }
    if (op == 0x1c7) {
        x64_cmpxchg_pair(dst, ext, w);
        return;
    }
    if (bit_string(op) && op != 0x1ba && dst.memory) {
        // The register names a signed bit offset in a memory bit string.
        // Select the containing operand before checking guest permissions.
        u64 offset = sext(rhs & ~(w * 8ul - 1), w * 8);
        dst.addr += (long)offset / 8;
    }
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
    unsigned width = w;
    if (op == 0x1b6 || op == 0x1be)
        width = 1;
    if (op == 0x1b7 || op == 0x1bf)
        width = 2;
    if (op == 0x63 && w == 8)
        width = 4;
    u64 lhs;
    if (dst.memory) {
        // Preflight both accesses for an RMW before it mutates flags, a
        // source register or a shared view, including failed CMPXCHG.
        int writes = modifying_bit || alu_store || (group && ext != 7) || x64_exchange(op) ||
                     ((op == 0xf6 || op == 0xf7) && (ext == 2 || ext == 3)) || op == 0xc0 ||
                     op == 0xc1 || (op >= 0xd0 && op <= 0xd3) || double_shift_opcode(op) ||
                     ((op == 0xff || op == 0xfe) && ext <= 1);
        const u8 *p = cpu_access(dst.addr, width, writes ? R | W : R);
        if (!p)
            return;
        lhs = decode(p, width);
    } else
        lhs = getreg(dst.id, width);
    if (double_shift_opcode(op)) {
        put(dst, w, x64_double_shift(op & 8, lhs, rhs, w, double_count));
        return;
    }
    if (op == 0x6b || op == 0x69 || op == 0x1af) {
        __int128 product = (__int128)(long)sext(lhs, 8 * w) * (long)sext(rhs, 8 * w);
        carry = overflow = product != (long)sext((u64)product, 8 * w);
        setreg(src, w, (u64)product);
        return;
    }
    // One instruction is indivisible in the interpreter. No shared host
    // mapping exists, and scheduling is permitted only between instructions.
    if ((op & ~1u) == 0x86 || (op & ~1u) == 0x1c0) {
        u64 next = op < 256 ? rhs : arithmetic(lhs, rhs, w, 0, 1);
        setreg(src, w, lhs);
        put(dst, w, next);
        return;
    }
    if ((op & ~1u) == 0x1b0) {
        arithmetic(reg[0], lhs, w, 1, 1);
        if (zero)
            put(dst, w, rhs);
        else {
            if (dst.memory)
                put(dst, w, lhs); // CMPXCHG requires write access even on a mismatch.
            setreg(0, w, lhs);
        }
        return;
    }
    if (op == 0xf6 || op == 0xf7) {
        if (!ext)
            arithmetic(lhs & rhs, 0, w, 0, 1);
        else if (ext == 1)
            fail("reserved x64 group 3 operation", ext);
        else if (ext == 2)
            put(dst, w, ~lhs);
        else if (ext == 3)
            put(dst, w, arithmetic(0, lhs, w, 1, 1));
        else if (ext < 6)
            x64_product(w, ext == 5, lhs);
        else
            x64_divide(w, ext == 7, lhs);
        return;
    }
    if (bit_string(op)) {
        u64 mask = 1ul << (rhs & (w * 8 - 1));
        carry = !!(lhs & mask);
        if (modifying_bit)
            put(dst, w, bit == 5 ? lhs | mask : bit == 6 ? lhs & ~mask : lhs ^ mask);
        return;
    }
    if (op == 0xc0 || op == 0xc1 || (op >= 0xd0 && op <= 0xd3)) {
        unsigned count = op < 0xd0 ? rhs : op < 0xd2 ? 1 : (u8)reg[1];
        put(dst, w, x64_shift(ext, lhs, w, count));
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
    if (op == 0x63 || op == 0x1be || op == 0x1bf) {
        setreg(src, w, sext(lhs, width * 8));
        return;
    }
    if (op == 0x8b || op == 0x8a || op == 0x1b6 || op == 0x1b7) {
        setreg(src, w, lhs);
        return;
    }
    if (op == 0xff && ext == 2) {
        if (push(pc))
            pc = lhs;
        return;
    }
    if ((op == 0xff || op == 0xfe) && ext <= 1) {
        int old = carry;
        put(dst, w, arithmetic(lhs, 1, w, ext, 1));
        carry = old;
        return;
    }
    if (direct && (op & 2)) {
        u64 x = lhs;
        lhs = rhs;
        rhs = x;
        dst = (Operand){src, 0, 0, 0};
    }
    int test = op == 0x84 || op == 0x85;
    if (!group && !direct && !test)
        fail("unsupported x64 instruction", op);
    unsigned kind = group ? ext : test ? 4 : op >> 3;
    u64 result = x64_alu(kind, lhs, rhs, w);
    if (kind != 7 && !test)
        put(dst, w, result);
}
#undef FETCH
