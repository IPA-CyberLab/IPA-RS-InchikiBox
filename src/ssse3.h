// Legacy 128-bit SSSE3 only. 66 0F 3A 0F has a trailing byte, while
// the accepted 66 0F 38 operations have no immediate. No MMX or VEX.
static int ssse3_opcode(unsigned map, unsigned op) {
    return (map == 0x3a && op == 15) || (map == 0x38 && (op <= 11 || (op >= 28 && op <= 30)));
}
static u16 signed_word(long value) {
    return value < -32768 ? -32768 : value > 32767 ? 32767 : value;
}
static long signed_element(const u8 *p, unsigned width) {
    return (long)sext(decode(p, width), 8 * width);
}
static void ssse3(u8 *dst, const u8 *src, unsigned op, unsigned shift) {
    // Both inputs can refer to the same XMM register. Defer writes until
    // all reads are complete, including horizontal pairs and lookup masks.
    u8 out[16];
    if (op == 0) { // PSHUFB
        for (unsigned i = 0; i < 16; i++)
            out[i] = src[i] & 128 ? 0 : dst[src[i] & 15];
    } else if (op == 15) { // PALIGNR: low half is the explicit source.
        for (unsigned i = 0; i < 16; i++) {
            unsigned j = i + shift;
            out[i] = j < 16 ? src[j] : j < 32 ? dst[j - 16] : 0;
        }
    } else if (op == 4) { // PMADDUBSW
        for (unsigned i = 0; i < 16; i += 2) {
            long a = dst[i] * signed_element(src + i, 1);
            long b = dst[i + 1] * signed_element(src + i + 1, 1);
            encode(out + i, 2, signed_word(a + b));
        }
    } else if (op <= 7) { // PHADD, PHSUB
        unsigned width = (op & 3) == 2 ? 4 : 2;
        for (unsigned i = 0; i < 16; i += width) {
            const u8 *p = (i < 8 ? dst : src) + 2 * (i % 8);
            long a = signed_element(p, width), b = signed_element(p + width, width);
            long result = op & 4 ? a - b : a + b;
            encode(out + i, width, (op & 3) == 3 ? signed_word(result) : result);
        }
    } else if (op == 11) { // PMULHRSW wraps the single positive overflow.
        for (unsigned i = 0; i < 16; i += 2) {
            long product = signed_element(dst + i, 2) * signed_element(src + i, 2);
            encode(out + i, 2, (u64)(product + 16384) >> 15);
        }
    } else { // PSIGNB/W/D and PABSB/W/D
        int absolute = op >= 28;
        unsigned width = 1u << (op - (absolute ? 28 : 8));
        for (unsigned i = 0; i < 16; i += width) {
            long sign = signed_element(src + i, width);
            u64 x = decode((absolute ? src : dst) + i, width);
            encode(out + i, width, sign < 0 ? 0 - x : sign ? x : 0);
        }
    }
    move_vector(dst, out, 16);
}
