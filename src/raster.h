// Truth table bits are indexed by (pattern, source, destination).
static inline u32 apply_rop(unsigned op, u32 p, u32 s, u32 d) {
    if (op == 0xcc)
        return s;
    if (op == 0xf0)
        return p;
    if (op == 0x66)
        return s ^ d;
    if (op == 0x55)
        return ~d;
    u32 result = 0;
    for (unsigned i = 0; i < 8; i++)
        if (op >> i & 1)
            result |= (i & 4 ? p : ~p) & (i & 2 ? s : ~s) & (i & 1 ? d : ~d);
    return result;
}
static inline int needs_source(unsigned op) {
    return (op ^ (op >> 2)) & 0x33;
}
static inline int needs_pattern(unsigned op) {
    return (op ^ (op >> 4)) & 15;
}
