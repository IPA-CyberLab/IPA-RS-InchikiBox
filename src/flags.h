static int zero, carry, negative, overflow, parity, auxiliary, direction_flag;
static u32 arm_nzcv(void) {
    return ((u32)negative << 31) | ((u32)zero << 30) | ((u32)carry << 29) | ((u32)overflow << 28);
}
static void set_arm_nzcv(u32 bits) {
    negative = !!(bits & (1u << 31));
    zero = !!(bits & (1u << 30));
    carry = !!(bits & (1u << 29));
    overflow = !!(bits & (1u << 28));
}
enum { X64Changeable = 0xcd5 };
static u32 x64_status(void) {
    return 0x202 | carry | (parity << 2) | (auxiliary << 4) | (zero << 6) | (negative << 7) |
           (direction_flag << 10) | (overflow << 11);
}
static void set_x64_status(u32 bits) {
    carry = bits & 1;
    parity = !!(bits & 4);
    auxiliary = !!(bits & 16);
    zero = !!(bits & 64);
    negative = !!(bits & 128);
    direction_flag = !!(bits & 1024);
    overflow = !!(bits & 2048);
}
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
        auxiliary = !!((a ^ b ^ result) & 16);
    }
    return result;
}
// Include the incoming bit without losing a carry when b+1 wraps. For
// subtraction ARM feeds !C into the borrow and reports !borrow in C.
static u64 with_carry(u64 a, u64 b, unsigned bytes, int sub, int set) {
    int input = carry ^ (arm && sub);
    a &= mask(bytes);
    b &= mask(bytes);
    u64 result = arithmetic(a, b + input, bytes, sub, set);
    if (set) {
        carry = sub ? ((a < b || (input && a == b)) ^ arm) : (result < a || (input && result == a));
        u64 sign = 1ul << (8 * bytes - 1);
        overflow = !!((a ^ result) & (sub ? a ^ b : ~(a ^ b)) & sign);
        auxiliary = !!((a ^ b ^ result) & 16);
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
