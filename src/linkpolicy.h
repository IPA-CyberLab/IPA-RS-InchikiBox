// Summarize public control metadata. Never dereference a VA found in a
// load configuration record, or expose cookie, pointer or path values.
enum {
    LinkDebugKinds,
    LinkStructSize,
    LinkFieldsLow,
    LinkFieldsHigh,
    LinkGuardFlags,
    LinkTargets,
    LinkAddressTaken,
    LinkLongJumps,
    LinkEhTargets,
    LinkExportBase,
    LinkExportCount,
    LinkNamedExports
};
_Static_assert(LinkNamedExports + 1 == LinkPolicyWords, "link policy size");
static int link_policy(LinkInput *in, LinkInventory *r, u64 exports, u64 debug, u64 config) {
    unsigned *p = r->policy;
    u8 buf[512];
    unsigned width = r->machine == 0x14c ? 4 : 8;
    if (exports) {
        if (!(u32)exports || exports >> 32 < 40 || !link_fetch(in, (u32)exports, buf, 40))
            return 0;
        for (unsigned i = 0; i < 3; i++)
            p[LinkExportBase + i] = decode(buf + 16 + 4 * i, 4);
        if (p[LinkNamedExports] > p[LinkExportCount])
            return 0;
    }
    if (debug) {
        unsigned bytes = debug >> 32;
        if (!(u32)debug || !bytes || bytes % 28 || bytes > 32 * 28)
            return 0;
        for (unsigned i = 0; i < bytes; i += 28) {
            if (!link_fetch(in, (u64)(u32)debug + i, buf, 28))
                return 0;
            unsigned kind = decode(buf + 12, 4);
            p[LinkDebugKinds] |= 1u << (kind < 31 ? kind : 31);
        }
    }
    if (!config)
        return 1;
    unsigned n = config >> 32;
    if (!(u32)config || n < 4 || n > width * 64 || !link_fetch(in, (u32)config, buf, n))
        return 0;
    unsigned size = p[LinkStructSize] = decode(buf, 4);
    if (size < 4 || size > n)
        return 0;
    for (unsigned i = 0; i < size; i++)
        if (buf[i]) {
            unsigned index = i / width;
            p[LinkFieldsLow + index / 32] |= 1u << (index % 32);
        }
    // Flags, count of function IDs, address-taken imports, long jumps
    // and EH continuations. PE32 and PE32+ use different offsets.
    const unsigned offsets[2][5] = {{88, 84, 108, 116, 168}, {144, 136, 168, 184, 272}};
    for (unsigned i = 0; i < 5; i++) {
        unsigned off = offsets[width == 8][i], bytes = i ? width : 4;
        if (size <= off)
            continue;
        if (size < off + bytes)
            return 0;
        u64 value = decode(buf + off, bytes);
        if (value > 0xffffffffu)
            return 0;
        p[LinkGuardFlags + i] = value;
    }
    return 1;
}
