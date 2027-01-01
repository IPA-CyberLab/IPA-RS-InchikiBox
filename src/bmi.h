// Three-byte VEX integer encodings do not access any SIMD state.
static u64 bmi_scatter(u64 value, u64 positions, int deposit) {
    u64 result = 0;
    for (u64 packed = 1; positions; packed <<= 1) {
        u64 sparse = positions & -positions;
        if (value & (deposit ? packed : sparse))
            result |= deposit ? sparse : packed;
        positions &= positions - 1;
    }
    return result;
}
static void x64_bmi(const X64Fetch *view, int gs) {
    unsigned lead = FETCH(1), mode = FETCH(1), op = FETCH(1);
    unsigned map = lead & 31, pp = mode & 3;
    unsigned rex = ((~lead >> 5) & 7) | ((mode >> 4) & 8), v = (~mode >> 3) & 15;
    unsigned w = mode & 128 ? 8 : 4, bits = 8 * w;
    // L must be zero. Only RORX has an immediate, and it requires
    // the encoded vvvv bits to be all ones. Reject before data access.
    int rotate = map == 3 && pp == 3 && op == 0xf0 && !v;
    int regular = map == 2 && (((op == 0xf2 || op == 0xf3) && !pp) || (op == 0xf5 && pp != 1) ||
                               (op == 0xf6 && pp == 3) || op == 0xf7);
    if ((mode & 4) || (!regular && !rotate))
        fail("unsupported x64 VEX encoding", lead << 16 | mode << 8 | op);
    unsigned byte = FETCH(1), ext = (byte >> 3) & 7;
    if (op == 0xf3 && (ext < 1 || ext > 3))
        fail("reserved x64 BLS operation", ext);
    Operand operand = {0};
    modrm(view, byte, rex, &operand);
    if (pending_trap)
        return;
    unsigned immediate = rotate ? FETCH(1) : 0;
    // The completion PC for RIP-relative addressing includes RORX imm8.
    // Read every source before writing any register, including MULX.
    u64 x;
    if (operand.memory) {
        u64 address = operand.addr + (operand.rip ? pc : 0) + (gs ? TEB : 0);
        const u8 *data = cpu_access(address, w, R);
        if (!data)
            return;
        x = decode(data, w);
    } else
        x = getreg(operand.id, w);
    u64 y = getreg(v, w), result;
    unsigned dst = ext + 2 * (rex & 4), count = y & (bits - 1);
    int flags = 1, cf = 0;
    if (rotate) {
        count = immediate & (bits - 1);
        result = count ? (x >> count) | (x << (bits - count)) : x;
        flags = 0;
    } else if (op == 0xf2) // ANDN
        result = x & ~y;
    else if (op == 0xf3) { // BLSR, BLSMSK, BLSI
        dst = v;
        cf = ext == 3 ? x != 0 : x == 0;
        result = ext == 1 ? x & (x - 1) : ext == 2 ? x ^ (x - 1) : x & -x;
    } else if (op == 0xf5 && !pp) { // BZHI
        unsigned index = (u8)y;
        cf = index >= bits;
        result = cf ? x : x & ((1ul << index) - 1);
    } else if (op == 0xf5) { // PEXT, PDEP
        result = bmi_scatter(y, x, pp == 3);
        flags = 0;
    } else if (op == 0xf6) { // MULX writes the high half last.
        unsigned __int128 product = (unsigned __int128)x * getreg(2, w);
        setreg(v, w, (u64)product);
        result = product >> bits;
        flags = 0;
    } else if (!pp) { // BEXTR
        unsigned start = (u8)y, length = (u8)(y >> 8);
        result = start < bits ? x >> start : 0;
        if (length < bits)
            result &= (1ul << length) - 1;
    } else { // SHLX, SARX, SHRX
        result = pp == 1 ? x << count : lane_right(x, w, count, pp == 2);
        flags = 0;
    }
    result &= mask(w);
    if (flags) {
        zero = !result;
        negative = !!(result >> (bits - 1));
        carry = cf;
        overflow = auxiliary = parity = 0;
    }
    setreg(dst, w, result);
}
