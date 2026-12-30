// Four little-endian MSIFILEHASHINFO words for legacy file comparison.
// Never used for package authorization, signatures or session isolation.
// RFC 1321 sections 3.1-3.5, with T[i] = floor(2^32 * abs(sin(i+1))).
static void msi_hash_block(u32 result[4], const u8 *bytes) {
    static const u32 add[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613,
        0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193,
        0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d,
        0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
        0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122,
        0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
        0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665, 0xf4292244,
        0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb,
        0xeb86d391};
    static const u8 rotation[4][4] = {
        {7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    u32 word[16];
    for (unsigned i = 0; i < 16; i++)
        word[i] = decode(bytes + i * 4, 4);
    u32 a = result[0], b = result[1], c = result[2], d = result[3];
    for (unsigned i = 0; i < 64; i++) {
        u32 mix;
        unsigned index;
        switch (i / 16) {
        case 0:
            mix = d ^ (b & (c ^ d));
            index = i;
            break;
        case 1:
            mix = c ^ (d & (b ^ c));
            index = (i * 5 + 1) & 15;
            break;
        case 2:
            mix = b ^ c ^ d;
            index = (i * 3 + 5) & 15;
            break;
        default:
            mix = c ^ (b | ~d);
            index = (i * 7) & 15;
            break;
        }
        unsigned n = rotation[i / 16][i & 3];
        u32 value = a + mix + word[index] + add[i];
        a = d;
        d = c;
        c = b;
        b += (value << n) | (value >> (32 - n));
    }
    result[0] += a;
    result[1] += b;
    result[2] += c;
    result[3] += d;
}
static void msi_hash_tail(u32 result[4], const u8 *tail, u32 bytes) {
    unsigned rem = bytes & 63;
    u8 blocks[128] = {0};
    memcpy(blocks, tail, rem);
    blocks[rem] = 128;
    unsigned final = rem >= 56 ? 64 : 0;
    for (unsigned i = 0; i < 8; i++)
        blocks[final + 56 + i] = ((u64)bytes * 8) >> (8 * i);
    msi_hash_block(result, blocks);
    if (final)
        msi_hash_block(result, blocks + 64);
}
static u32 msi_hash_contents(u64 handle, u32 result[4]) {
    _Static_assert(FileBytes % 64 == 0, "all non-final replies contain whole blocks");
    Message m = {.op = SizeDisk, .value = handle};
    if (!rpc(&m))
        return last_error;
    // One call may not consume a full IPC allowance, even on a large volume.
    if (m.b || m.a > 3 * PipeBurst / 4)
        return 50;
    u32 size = m.a;
    // Windows Installer reports an all-zero tuple for an empty file.
    // Size and sharing have already been checked through the broker.
    if (!size) {
        memset(result, 0, 4 * sizeof *result);
        return 0;
    }
    const u8 *tail = m.data;
    for (u32 pos = 0; pos < size;) {
        unsigned chunk = size - pos > FileBytes ? FileBytes : size - pos;
        u32 status = binary_read(&m, handle, pos, chunk);
        if (status)
            return status;
        unsigned j = 0;
        for (; j + 64 <= chunk; j += 64)
            msi_hash_block(result, m.data + j);
        tail = m.data + j;
        pos += chunk;
    }
    msi_hash_tail(result, tail, size);
    return 0;
}
static u32 msi_file_hash(const u64 *a, int wide) {
    if (!a[0] || (u32)a[1] || !a[2] || load(a[2], 4) != 20)
        return 87;
    ResolvedPath path;
    if (!resolve_path(a[0], wide, 0, &path))
        return last_error;
    if (!path.relative.ch[0] || path.trailing)
        return 5;
    u64 h = msi_open_read(&path.relative);
    if (h == ~0ul)
        return last_error;
    u32 result[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    u32 status = msi_finish_read(h, msi_hash_contents(h, result));
    if (status)
        return status;
    access_at(a[2], 20, W);
    for (unsigned i = 0; i < 4; i++)
        save(a[2] + 4 + 4 * i, 4, result[i]);
    return 0;
}
