#include "vector.h"
// Mandatory prefixes have already been consumed. Unsupported encodings
// must be rejected before reading any guest operands.
static void sse(unsigned op, unsigned prefix, unsigned rex) {
    unsigned kind = 0, width = 1;
    int load_v = 0, store_v = 0, aligned = 1, scalar = 0, shuffle = 0;
    if (prefix == 0xf3 && (op == 0x6f || op == 0x7f)) {
        aligned = 0;
        load_v = op == 0x6f;
        store_v = !load_v;
    } else if (prefix == 0x66) {
        switch (op) {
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
        case 0x70:
            shuffle = 1;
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
        fail("unsupported x64 SIMD prefix", prefix);
    unsigned byte = FETCH(1);
    u8 *xmm = vectors[((byte >> 3) & 7) + 2 * (rex & 4)];
    Operand other = {0};
    modrm(byte, rex, &other);
    if (pending_trap)
        return;
    unsigned order = shuffle ? FETCH(1) : 0;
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
    u8 *v = other.memory ? cpu_access(other.addr, 16, store_v ? W : R) : vectors[other.id];
    if (!v)
        return;
    if (load_v)
        move_vector(xmm, v, 16);
    else if (store_v)
        move_vector(v, xmm, 16);
    else if (shuffle) {
        u8 temp[16];
        for (unsigned i = 0; i < 4; i++)
            move_vector(temp + i * 4, v + 4 * ((order >> (2 * i)) & 3), 4);
        move_vector(xmm, temp, 16);
    } else
        lanes(xmm, xmm, v, width, 16, kind);
}
