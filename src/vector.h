#pragma once
#include "packed.h"
// All lanes are little endian, including when a source aliases the destination.
enum {
    VectorAdd,
    VectorSub,
    VectorXor,
    VectorAnd,
    VectorOr,
    VectorAndNot,
    VectorEqual,
    VectorTest
};
static void lanes(u8 *dst, const u8 *a, const u8 *b, unsigned size, unsigned bytes, unsigned op) {
    for (unsigned i = 0; i < bytes; i += size) {
        u64 x = decode(a + i, size), y = decode(b + i, size);
        u64 result;
        switch (op) {
        case VectorAdd:
            result = x + y;
            break;
        case VectorSub:
            result = x - y;
            break;
        case VectorXor:
            result = x ^ y;
            break;
        case VectorAnd:
            result = x & y;
            break;
        case VectorOr:
            result = x | y;
            break;
        case VectorAndNot:
            result = ~x & y;
            break;
        case VectorEqual:
            result = x == y ? ~0ul : 0;
            break;
        case VectorTest:
            result = (x & y) ? ~0ul : 0;
            break;
        default:
            fail("vector operation", op);
        }
        encode(dst + i, size, result);
    }
    for (unsigned i = bytes; i < 16; i++)
        dst[i] = 0;
}
static void move_vector(u8 *dst, const u8 *src, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        dst[i] = src[i];
}
