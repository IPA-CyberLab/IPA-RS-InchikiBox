#include "vector.h"
#include "ssefloat.h"
#include "sseint.h"
#include "ssse3.h"
#include "sse41.h"
#include "sse42.h"
// Mandatory prefixes have already been consumed. Unsupported encodings
// must be rejected before reading any guest operands.
static void sse(const X64Fetch *view, unsigned op, unsigned prefix, unsigned rex) {
    if (sse_float_opcode(op, prefix)) {
        sse_float(view, op, prefix, rex);
        return;
    }
    if (prefix == 0x66 &&
        (op == 0x10 || op == 0x11 || op == 0x28 || op == 0x29 || (op >= 0x54 && op <= 0x57)))
        prefix = 0;
    PackedSse packed = prefix == 0x66 ? packed_sse[op] : (PackedSse){0};
    unsigned kind = 0, width = 1;
    int load_v = 0, store_v = 0, aligned = 1, scalar = 0, shuffle = 0;
    int high = 0, unpack = 0, mask = 0;
    unsigned third = 0, operand_bytes = 16;
    enum {
        Basic,
        Narrow,
        Product,
        Shift,
        Supplemental,
        Integer41,
        Round41,
        Blend41,
        Sad41,
        StreamLoad,
        UnalignedLoad,
        Duplicate3,
        Horizontal3,
        Dot41,
        String42
    } special = Basic;
    if (prefix == 0xf2 && op == 0xf0) {
        special = UnalignedLoad;
        aligned = 0;
        load_v = 1;
    } else if ((prefix == 0xf3 && (op == 0x12 || op == 0x16)) || (prefix == 0xf2 && op == 0x12)) {
        special = Duplicate3;
        width = prefix == 0xf2 ? 8 : 4;
        high = op == 0x16;
        operand_bytes = width == 8 ? 8 : 16;
        aligned = operand_bytes == 16;
    } else if ((prefix == 0x66 || prefix == 0xf2) && (op == 0x7c || op == 0x7d || op == 0xd0)) {
        special = Horizontal3;
        width = prefix == 0x66 ? 8 : 4;
    } else if ((!prefix || prefix == 0x66) &&
               (op == 0xc6 || op == 0x50 || op == 0x14 || op == 0x15)) {
        width = prefix ? 8 : 4;
        shuffle = op == 0xc6;
        mask = op == 0x50;
        unpack = op == 0x14 || op == 0x15;
        high = op == 0x15;
    } else if ((prefix == 0xf2 || prefix == 0xf3) && op == 0x70) {
        shuffle = 1;
        width = 2;
        high = prefix == 0xf3;
    } else if (prefix == 0xf3 && (op == 0x6f || op == 0x7f)) {
        aligned = 0;
        load_v = op == 0x6f;
        store_v = !load_v;
    } else if (prefix == 0x66) {
        switch (op) {
        case 0xc4:
        case 0xc5:
            sse_element(view, op, rex);
            return;
        case 0x38:
        case 0x3a:
            third = FETCH(1);
            if (op == 0x3a && third >= 0x60 && third <= 0x63) {
                special = String42;
                break;
            }
            if (op == 0x38 && third == 0x37) {
                packed = (PackedSse){.operation = LaneGreater, .width = 8};
                break;
            }
            if (op == 0x38 && third == 0x2a) {
                // MOVNTDQA: ordinary guest RAM, no WC mapping or device access.
                special = StreamLoad;
                load_v = 1;
                break;
            }
            if (op == 0x38 && (third == 0x10 || third == 0x14 || third == 0x15)) {
                special = Blend41;
                width = third == 0x10 ? 1 : third == 0x14 ? 4 : 8;
                break;
            }
            if (op == 0x3a && third >= 12 && third <= 14) {
                special = Blend41;
                width = third == 12 ? 4 : third == 13 ? 8 : 2;
                break;
            }
            if (op == 0x3a && (third == 0x40 || third == 0x41)) {
                special = Dot41;
                width = third == 0x40 ? 4 : 8;
                break;
            }
            if (op == 0x3a && third == 0x42) {
                special = Sad41;
                break;
            }
            if (op == 0x3a && third >= 8 && third <= 11) {
                special = Round41;
                width = third & 1 ? 8 : 4;
                aligned = third < 10;
                operand_bytes = aligned ? 16 : width;
                break;
            }
            if (op == 0x3a &&
                ((third >= 0x14 && third <= 0x17) || (third >= 0x20 && third <= 0x22))) {
                sse_element(view, third, rex);
                return;
            }
            if (op == 0x38 && sse41_bytes(third)) {
                special = Integer41;
                operand_bytes = sse41_bytes(third);
                aligned = operand_bytes == 16;
                break;
            }
            if (!ssse3_opcode(op, third))
                fail("unsupported x64 SIMD opcode", (op << 8) | third);
            special = Supplemental;
            break;
        case 0x6f:
            load_v = 1;
            break;
        case 0x7f:
            store_v = 1;
            break;
        case 0x6e:
        case 0x7e:
            scalar = 1;
            break;
        case 0x71:
        case 0x72:
        case 0x73: {
            unsigned byte = FETCH(1);
            if (byte < 0xc0)
                fail("x64 immediate packed shift requires register", byte);
            unsigned id = (byte & 7) + 8 * (rex & 1);
            unsigned count = FETCH(1);
            sse_shift(vectors[id], 1u << (op & 3), byte >> 3 & 7, count);
            return;
        }
        case 0xd1:
        case 0xd2:
        case 0xd3:
        case 0xe1:
        case 0xe2:
        case 0xf1:
        case 0xf2:
        case 0xf3:
            special = Shift;
            break;
        case 0x70:
            shuffle = 1;
            width = 4;
            break;
        case 0xd7:
            mask = 1;
            break;
        case 0x63:
        case 0x67:
        case 0x6b:
            special = Narrow;
            break;
        case 0xe4:
        case 0xe5:
        case 0xf4:
        case 0xf5:
        case 0xf6:
            special = Product;
            break;
        case 0x60:
        case 0x61:
        case 0x62:
        case 0x68:
        case 0x69:
        case 0x6a:
        case 0x6c:
        case 0x6d:
            unpack = 1;
            width = op >= 0x6c ? 8 : 1u << (op & 3);
            high = op >= 0x6c ? op & 1 : !!(op & 8);
            break;
        case 0xfc:
        case 0xfd:
        case 0xfe:
        case 0xd4:
            width = op == 0xd4 ? 8 : 1u << (op - 0xfc);
            kind = VectorAdd;
            break;
        case 0xf8:
        case 0xf9:
        case 0xfa:
        case 0xfb:
            width = 1u << (op - 0xf8);
            kind = VectorSub;
            break;
        case 0x74:
        case 0x75:
        case 0x76:
            width = 1u << (op - 0x74);
            kind = VectorEqual;
            break;
        case 0xef:
            kind = VectorXor;
            break;
        case 0xdb:
            kind = VectorAnd;
            break;
        case 0xeb:
            kind = VectorOr;
            break;
        case 0xdf:
            kind = VectorAndNot;
            break;
        default:
            if (!packed.operation)
                fail("unsupported x64 SSE2", op);
        }
    } else if (!prefix) {
        switch (op) {
        case 0x10:
        case 0x28:
            load_v = 1;
            aligned = op == 0x28;
            break;
        case 0x11:
        case 0x29:
            store_v = 1;
            aligned = op == 0x29;
            break;
        case 0x57:
            kind = VectorXor;
            break;
        case 0x54:
            kind = VectorAnd;
            break;
        case 0x55:
            kind = VectorAndNot;
            break;
        case 0x56:
            kind = VectorOr;
            break;
        default:
            fail("unsupported x64 SSE", op);
        }
    } else
        fail("unsupported x64 SIMD prefix and opcode", (prefix << 16) | 0x0f00 | op);
    unsigned byte = FETCH(1);
    unsigned dst = ((byte >> 3) & 7) + 2 * (rex & 4);
    u8 *xmm = vectors[dst];
    if (special == UnalignedLoad && byte >= 0xc0)
        fail("x64 LDDQU requires memory", byte);
    if (special == StreamLoad && byte >= 0xc0)
        fail("x64 MOVNTDQA requires memory", byte);
    if (mask && byte < 0xc0)
        fail("x64 SIMD mask requires a register", byte);
    Operand other = {0};
    modrm(view, byte, rex, &other);
    if (pending_trap)
        return;
    unsigned order = (shuffle || op == 0x3a) ? FETCH(1) : 0;
    if (other.rip)
        other.addr += pc;
    if (scalar) {
        unsigned w = rex & 8 ? 8 : 4;
        if (op == 0x7e)
            put(other, w, decode(xmm, w));
        else {
            const u8 *p = other.memory ? cpu_access(other.addr, w, R) : 0;
            if (other.memory && !p)
                return;
            u64 value = p ? decode(p, w) : getreg(other.id, w);
            encode(xmm, 8, value);
            encode(xmm + 8, 8, 0);
        }
        return;
    }
    if (other.memory && aligned && (other.addr & 15))
        fail("unaligned x64 SIMD", other.addr);
    u8 *v =
        other.memory ? cpu_access(other.addr, operand_bytes, store_v ? W : R) : vectors[other.id];
    if (!v)
        return;
    if (special == Supplemental)
        ssse3(xmm, v, third, order);
    else if (special == String42)
        sse_string_compare(xmm, v, third, order, rex);
    else if (special == Horizontal3)
        sse_horizontal(xmm, v, op, width);
    else if (special == Duplicate3) {
        // A source may be XMMd itself. Read each pair before the first write.
        for (unsigned i = 0; i < 16; i += 2 * width) {
            u64 value = decode(v + i + high * width, width);
            encode(xmm + i, width, value);
            encode(xmm + i + width, width, value);
        }
    } else if (special == Dot41)
        sse41_dot(xmm, v, width, order);
    else if (special == Blend41)
        sse41_blend(xmm, v, width, op == 0x38, order);
    else if (special == Sad41)
        sse41_sad(xmm, v, order);
    else if (special == Round41) {
        unsigned mode = order & 4 ? fp_rounding() : order & 3;
        for (unsigned i = 0; i < operand_bytes; i += width) {
            u64 value = fp_integral(width, decode(v + i, width), mode, !(order & 8));
            encode(xmm + i, width, value);
        }
    } else if (special == Integer41)
        sse41_integer(xmm, v, third);
    else if (special == Shift)
        sse_shift(xmm, 1u << (op & 3), ((op >> 4) - 12) * 2, decode(v, 8));
    else if (special == Product)
        sse_product(xmm, v, op);
    else if (special == Narrow)
        sse_pack(xmm, v, op);
    else if (packed.operation) {
        packed_lanes(xmm, xmm, v, packed.width, 16, packed.operation, packed.unsign);
    } else if (mask) {
        u32 bits = 0;
        for (unsigned i = 0; i < 16 / width; i++)
            bits |= (v[(i + 1) * width - 1] >> 7) << i;
        setreg(dst, 4, bits);
    } else if (load_v)
        move_vector(xmm, v, 16);
    else if (store_v)
        move_vector(v, xmm, 16);
    else if (shuffle && width == 2) {
        // PSHUFLW / PSHUFHW copy the unaffected half from the source,
        // including when it differs from the destination. Read all words
        // before writing so an in-place permutation cannot feed itself.
        u8 temp[16];
        unsigned offset = high * 8;
        move_vector(temp, v, 16);
        for (unsigned i = 0; i < 4; i++) {
            unsigned from = (order >> (2 * i)) & 3;
            move_vector(temp + offset + 2 * i, v + offset + 2 * from, 2);
        }
        move_vector(xmm, temp, 16);
    } else if (shuffle) {
        u8 temp[16];
        unsigned count = 16 / width, shift = width == 4 ? 2 : 1;
        for (unsigned i = 0; i < count; i++) {
            const u8 *src = op == 0x70 || i >= count / 2 ? v : xmm;
            unsigned lane = (order >> (shift * i)) & (count - 1);
            move_vector(temp + i * width, src + width * lane, width);
        }
        move_vector(xmm, temp, 16);
    } else if (unpack) {
        u8 temp[16];
        for (unsigned i = 0; i < 8; i += width) {
            move_vector(temp + 2 * i, xmm + high * 8 + i, width);
            move_vector(temp + 2 * i + width, v + high * 8 + i, width);
        }
        move_vector(xmm, temp, 16);
    } else
        lanes(xmm, xmm, v, width, 16, kind);
}
