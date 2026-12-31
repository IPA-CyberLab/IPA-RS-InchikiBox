// This optional trailer belongs to the single ROOT\INCHIKI\0000 instance.
// The previous format is unchanged when there are no custom node values.
// Keep the marker disjoint from service, product and identity records.
static const u8 node_marker[8] = {'I', 'B', 'P', 'N', 'P', 0, 0, 1};
static unsigned save_node_record(u8 *p, unsigned pos) {
    if (!registry || !registry->node.count)
        return pos;
    unsigned size = NodeRecordHeader + node_data_bytes(&registry->node);
    if (!state_scope[0] || size > state_room() || pos > state_room() - size ||
        !value_room(&registry->node, registry->values, 0, 0, 0))
        fail("invalid property volume size", size);
    memcpy(p + pos, node_marker, sizeof node_marker);
    encode(p + pos + 8, 4, size - NodeRecordHeader);
    if (pack_pnp_fields(p + pos + NodeRecordHeader, &registry->node) != size - NodeRecordHeader)
        fail("device property encoder size", size);
    return pos + size;
}
static unsigned load_node_record(const u8 *p, unsigned pos, unsigned used) {
    if (pos > used)
        fail("short device property volume", pos);
    if (used - pos < 8 || decode(p + pos, 7) != decode(node_marker, 7))
        return pos;
    if (p[pos + 7] != node_marker[7] || !state_scope[0] || !registry ||
        used - pos < NodeRecordHeader + IdentityHeader)
        fail("invalid device property record", pos);
    unsigned n = decode(p + pos + 8, 4);
    PnpFields next;
    if (!n || n > used - pos - NodeRecordHeader - IdentityHeader ||
        !unpack_pnp_fields(&next, p + pos + NodeRecordHeader, n) ||
        !value_room(&next, registry->values, 0, 0, 0))
        fail("invalid device property contents", pos);
    registry->node = next;
    return pos + NodeRecordHeader + n;
}
