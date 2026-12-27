static int zero, carry, negative, overflow, parity;
static u64 mask(unsigned bytes) {
    return ~0ul >> (64 - 8 * bytes);
}
// C's count-leading-zeros builtin is undefined at zero. Both guest
// architectures specify the operand width in that case.
static unsigned leading_zeros(u64 value, unsigned bytes) {
    value &= mask(bytes);
    return value ? __builtin_clzll(value) - (64 - 8 * bytes) : 8 * bytes;
}
// CF means borrow on x86, C means no borrow on ARM.
static u64 arithmetic(u64 a, u64 b, unsigned bytes, int sub, int set) {
    u64 m = mask(bytes), sign = (m >> 1) + 1;
    a &= m;
    b &= m;
    u64 result = (sub ? a - b : a + b) & m;
    if (set) {
        zero = !result;
        negative = !!(result & sign);
        carry = sub ? ((a < b) ^ arm) : (result < a);
        overflow = !!((a ^ result) & (sub ? (a ^ b) : ~(a ^ b)) & sign);
        parity = !__builtin_parity((u8)result);
    }
    return result;
}
static int condition(unsigned c) {
    int value;
    if (arm) {
        switch (c >> 1) {
        case 0:
            value = zero;
            break;
        case 1:
            value = carry;
            break;
        case 2:
            value = negative;
            break;
        case 3:
            value = overflow;
            break;
        case 4:
            value = carry && !zero;
            break;
        case 5:
            value = negative == overflow;
            break;
        case 6:
            value = !zero && negative == overflow;
            break;
        default:
            return 1;
        }
    } else {
        switch (c >> 1) {
        case 0:
            value = overflow;
            break;
        case 1:
            value = carry;
            break;
        case 2:
            value = zero;
            break;
        case 3:
            value = carry || zero;
            break;
        case 4:
            value = negative;
            break;
        case 5:
            value = parity;
            break;
        case 6:
            value = negative != overflow;
            break;
        default:
            value = zero || negative != overflow;
            break;
        }
    }
    return value ^ (c & 1);
}
