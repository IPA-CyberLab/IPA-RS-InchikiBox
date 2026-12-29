// The security directory identifies file bytes, not an RVA. Validate this
// before the in-place move. Never copy the table into a guest section,
// treat it as loader data, or use its presence to make a trust decision.
static u64 certificate_frame(u64 *pos, u64 end, u8 tag) {
    u64 start = *pos;
    if (start > end || end - start < 2 || field(start, 1) != tag)
        fail("PE certificate frame", start);
    u64 size = field(start + 1, 1);
    *pos += 2;
    if (size >= 128) {
        unsigned bytes = size & 127;
        if (!bytes || bytes > 4 || bytes > end - *pos || !field(*pos, 1))
            fail("PE certificate length", start);
        size = 0;
        for (unsigned i = 0; i < bytes; i++)
            size = size * 256 + field((*pos)++, 1);
        if (size < 128)
            fail("PE noncanonical certificate length", start);
    }
    if (size > end - *pos)
        fail("truncated PE certificate frame", start);
    return *pos + size;
}
static void certificate_table(u64 offset, u64 bytes, u64 raw_end) {
    if (!offset && !bytes)
        return;
    if (driver_worker)
        fail("unsupported driver certificate", offset);
    if ((offset & 7) || (bytes & 7) || offset < raw_end || offset > length ||
        bytes != length - offset || bytes < 16)
        fail("PE certificate file bounds", offset);
    u64 size = field(offset, 4);
    if (size <= 8 || size > bytes || ((size + 7) & ~7ul) != bytes)
        fail("expected one PE certificate", size);
    if (field(offset + 4, 2) != 0x200 || field(offset + 6, 2) != 2)
        fail("unsupported WIN_CERTIFICATE", offset);
    // One DER ContentInfo with explicit SignedData. Check framing only.
    // The contents are opaque. No signer, digest or chain is verified.
    u64 pos = offset + 8, end = certificate_frame(&pos, offset + size, 0x30);
    if (length - end > 7 || (end != offset + size && size != bytes))
        fail("PE certificate trailing bytes", end);
    for (u64 i = end; i < length; i++)
        if (field(i, 1))
            fail("PE certificate padding", i);
    static const u8 signed_data[] = {0x06, 0x09, 0x2a, 0x86, 0x48, 0x86,
                                     0xf7, 0x0d, 0x01, 0x07, 0x02};
    if (end - pos < sizeof signed_data)
        fail("PE certificate content type", pos);
    for (unsigned i = 0; i < sizeof signed_data; i++)
        if (field(pos++, 1) != signed_data[i])
            fail("unsupported PE certificate content", pos - 1);
    if (certificate_frame(&pos, end, 0xa0) != end || certificate_frame(&pos, end, 0x30) != end ||
        pos == end)
        fail("PE certificate content bounds", pos);
}
