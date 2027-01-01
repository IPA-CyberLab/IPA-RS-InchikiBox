// Scalar implementation of the signed-count shifts in the ARM64 PE.
// Never ask C to shift by the width of a type, or overflow a signed type.
typedef unsigned char Byte;
typedef unsigned long long Q;
typedef unsigned U;

static Q shift(Q x, U bits, U kind, Byte raw) {
    Q sign = 1ull << (bits - 1), mask = sign | (sign - 1);
    int positive_only = kind & 1, negative = !positive_only && (x & sign);
    if (raw & 128) {
        U distance = 256 - raw;
        Q fill = negative ? ~0ull : 0;
        Q source = negative ? x | ~mask : x;
        if (distance > bits)
            return kind & 2 ? 0 : fill;
        Q result = distance == bits ? fill : (source >> distance) | (fill << (64 - distance));
        return result + ((kind & 2) ? (source >> (distance - 1)) & 1 : 0);
    }
    if (kind & 4) {
        Q maximum = positive_only ? mask : negative ? sign : sign - 1;
        Q magnitude = negative ? (-x & mask) : x;
        if (magnitude && (raw >= bits || magnitude > (maximum >> raw)))
            return maximum;
    }
    return raw >= bits ? 0 : (x << raw);
}

void transform(const Byte *in, Byte *out) {
    static const Byte widths[] = {1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2,
                                  4, 4, 4, 4, 8, 8, 8, 8, 1, 8, 1};
    static const Byte kinds[] = {0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 6, 7,
                                 2, 3, 4, 5, 0, 1, 6, 7, 4, 7, 1};
    for (U slot = 0; slot < 23; ++slot, out += 16) {
        U width = widths[slot], active = slot < 20 ? 16 : slot == 20 ? 1 : 8;
        for (U i = 0; i < 16; i += width) {
            Q x = 0;
            for (U j = 0; j < width; ++j)
                x |= (Q)in[i + j] << (8 * j);
            Q result = i < active ? shift(x, width * 8, kinds[slot], in[i + 16]) : 0;
            for (U j = 0; j < width; ++j)
                out[i + j] = result >> (8 * j);
        }
    }
}
