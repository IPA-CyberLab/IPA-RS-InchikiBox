#include "vector.h"
static int neon(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned q = (op >> 30) & 1, bytes = q ? 16 : 8;
    int unscaled = (op & 0x3f200c00) == 0x3c000000;
    if (unscaled || (op & 0x3f000000) == 0x3d000000) {
        unsigned width = 1u << (op >> 30);
        if (op & (1u << 23)) {
            if (width != 1)
                fail("reserved SIMD transfer", op);
            width = 16;
        }
        u64 addr = reg[n] + (unscaled ? sext(op >> 12, 9) : width * ((op >> 10) & 4095u));
        if (op & (1u << 22)) {
            move_vector(vectors[d], access_at(addr, width, R), width);
            for (unsigned j = width; j < 16; j++)
                vectors[d][j] = 0;
        } else
            move_vector(access_at(addr, width, W), vectors[d], width);
        return 1;
    }
    if ((op & 0xbf20fc00) == 0x0e208400 || (op & 0xbf20fc00) == 0x2e208400) {
        unsigned width = 1u << ((op >> 22) & 3);
        if (width == 8 && !q)
            fail("reserved SIMD width", op);
        lanes(vectors[d], vectors[n], vectors[m], width, bytes,
              (op & (1u << 29)) ? VectorSub : VectorAdd);
        return 1;
    }
    if ((op & 0xbfe0fc00) == 0x0e003c00) { // UMOV
        if (!m || (m & 15) == 0)
            fail("invalid UMOV index", op);
        unsigned width = 1u << __builtin_ctz(m);
        if ((width == 8) != q)
            fail("invalid UMOV width", op);
        if (d != 31)
            reg[d] = decode(vectors[n] + (m >> 1 & ~(width - 1)), width);
        return 1;
    }
    switch (op & 0xbfe0fc00) {
    case 0x0e201c00:
        lanes(vectors[d], vectors[n], vectors[m], 1, bytes, VectorAnd);
        return 1;
    case 0x0e601c00:
        lanes(vectors[d], vectors[m], vectors[n], 1, bytes, VectorAndNot);
        return 1;
    case 0x0ea01c00:
        lanes(vectors[d], vectors[n], vectors[m], 1, bytes, VectorOr);
        return 1;
    case 0x2e201c00:
        lanes(vectors[d], vectors[n], vectors[m], 1, bytes, VectorXor);
        return 1;
    }
    return 0;
}
