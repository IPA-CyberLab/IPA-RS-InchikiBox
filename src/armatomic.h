// A64 atomic operations. A mapped operand is granted for one instruction
// and all private accesses run to completion before another guest thread.
// This also gives acquire/release variants program order.
static u64 arm_atomic_address(unsigned n, unsigned size) {
    u64 address = reg[n]; // register 31 is SP for every address below
    if ((address & (size - 1)) || (n == 31 && (address & 15)))
        fail("unaligned A64 atomic", address);
    return address;
}
static void arm_cas(u32 op, unsigned d, unsigned n, unsigned m, int pair) {
    if (pair && ((m | d) & 1))
        fail("odd A64 CASP register", op);
    unsigned width = (pair ? 4u : 1u) << (op >> 30);
    unsigned size = pair ? width * 2 : width;
    u64 address = arm_atomic_address(n, size);
    u8 *p = cpu_access(address, size, R | W);
    if (!p)
        return;
    u64 low = decode(p, width), high = pair ? decode(p + width, width) : 0;
    if (low == (zr(m) & mask(width)) && (!pair || high == (zr(m + 1) & mask(width)))) {
        encode(p, width, zr(d));
        if (pair)
            encode(p + width, width, zr(d + 1));
    }
    // Do this after both stores. The compare, replacement and address
    // registers can alias. Pair X30,XZR discards the second result.
    if (m != 31)
        reg[m] = low;
    if (pair && m + 1 != 31)
        reg[m + 1] = high;
}
static void arm_lse(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned kind = (op >> 12) & 15, bytes = 1u << (op >> 30);
    if (kind > 8)
        fail("unsupported A64 atomic operation", op);
    u64 addr = arm_atomic_address(n, bytes);
    u8 *p = cpu_access(addr, bytes, R | W);
    if (!p)
        return;
    u64 old = decode(p, bytes), source = zr(m) & mask(bytes), next;
    switch (kind) {
    case 0:
        next = old + source;
        break; // ADD
    case 1:
        next = old & ~source;
        break; // CLR
    case 2:
        next = old ^ source;
        break; // EOR
    case 3:
        next = old | source;
        break; // SET
    case 8:
        next = source;
        break; // SWP
    default: {
        // Signed and unsigned maximum/minimum. Flip only the sign bit
        // for the signed ordering, retaining the original operand bits.
        u64 bias = kind & 2 ? 0 : 1ul << (bytes * 8 - 1);
        int source_larger = (source ^ bias) > (old ^ bias);
        next = source_larger != (int)(kind & 1) ? source : old;
        break;
    }
    }
    encode(p, bytes, next);
    if (d != 31)
        reg[d] = old;
}
static int arm_atomic(u32 op, unsigned d, unsigned n, unsigned m, unsigned t) {
    int compare_pair = (op & 0xbfa07c00u) == 0x08207c00u;
    if (compare_pair || (op & 0x3fa07c00) == 0x08a07c00) {
        arm_cas(op, d, n, m, compare_pair);
        return 1;
    }
    if ((op & 0x3f200c00u) == 0x38200000u) {
        arm_lse(op, d, n, m);
        return 1;
    }
    u32 atomic = op & 0x3ffffc00;
    int pair = (op & 0xbfa00000u) == 0x88200000u;
    if (!pair && atomic != 0x08dffc00 && atomic != 0x089ffc00 && atomic != 0x085f7c00 &&
        atomic != 0x085ffc00 && (op & 0x3fe07c00) != 0x08007c00)
        return 0;
    unsigned bytes = pair ? 4u << ((op >> 30) & 1) : 1u << (op >> 30);
    unsigned size = pair ? bytes * 2 : bytes;
    u64 addr = arm_atomic_address(n, size);
    if (op & (1u << 22)) {
        if (pair && (m != 31 || d == t))
            fail("invalid A64 exclusive load pair", op);
        const u8 *p = cpu_access(addr, size, R);
        if (!p)
            return 1;
        if (d != 31)
            reg[d] = decode(p, bytes);
        if (pair && t != 31)
            reg[t] = decode(p + bytes, bytes);
        if (atomic != 0x08dffc00) {
            reservation = addr;
            exclusive_bytes = size;
        }
    } else if (atomic == 0x089ffc00) {
        u8 *p = cpu_access(addr, bytes, W);
        if (p)
            encode(p, bytes, zr(d));
    } else {
        if (m == d || (pair && m == t) || (m == n && n != 31))
            fail("A64 exclusive register overlap", op);
        // Refresh a shared view's revision before checking the monitor.
        // A store via another mapping, even in another process, can clear it.
        if (exclusive_bytes == size && reservation == addr && addr - VIEW_BASE < VIEW_SPAN &&
            !cpu_access(addr, size, R))
            return 1;
        int success = exclusive_bytes == size && reservation == addr;
        exclusive_bytes = 0;
        if (success) {
            u8 *p = cpu_access(addr, size, W);
            if (!p)
                return 1;
            encode(p, bytes, zr(d));
            if (pair)
                encode(p + bytes, bytes, zr(t));
        }
        if (m != 31)
            reg[m] = !success;
    }
    return 1;
}
