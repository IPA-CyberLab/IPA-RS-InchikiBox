// Shared read-only input and pipe restrictions for offline format checks.
enum {
    AtRead = Audit == 0xc000003e ? 17 : 67,
    GetOwner = Audit == 0xc000003e ? 107 : 175,
    FileControl = Audit == 0xc000003e ? 72 : 25,
    Lock = Audit == 0xc000003e ? 73 : 32
};
static u32 size;
static int protect(void) {
    struct rule {
        u16 code;
        u8 yes, no;
        u32 k;
    } rules[] = {
        {32, 0, 0, 4}, {21, 1, 0, Audit}, {6, 0, 0, 0},
        {32, 0, 0, 0}, {21, 7, 0, Exit},
        {21, 0, 2, AtRead}, {32, 0, 0, 16}, {21, 4, 3, 0},
        {21, 0, 2, Write}, {32, 0, 0, 16}, {21, 1, 0, 1},
        {6, 0, 0, 0x50001}, {6, 0, 0, 0x7fff0000}
    };
    struct {
        u16 count;
        struct rule *code;
    } program = {sizeof rules / sizeof *rules, rules};
    if (call(Prctl, 22, 2, &program))
        return 0;
    return call(AtRead, 1, 0, 0) == -1 && call(Write, 2, 0, 0) == -1 &&
           call(Read, 0, 0, 0) == -1 && call(Write, 0, 0, 0) == -1 &&
           call(Socket, 2, 1, 0) == -1 && call(OpenAt, -100, "/", 0) == -1 &&
           call(Clone, -1, 0, 0) == -1 && sys(Map, 0, 4096, 3, 0x22, -1) == -1;
}
static int descriptors(unsigned minimum, unsigned maximum, unsigned multiple) {
    u8 st[256];
    unsigned mode = Audit == 0xc000003e ? 24 : 16;
    long flags = call(FileControl, 0, 3, 0);
    if (flags < 0 || (flags & 3) || call(StatFd, 1, st, 0) ||
        (decode(st + mode, 4) & 0170000) != 0010000 || call(StatFd, 0, st, 0) ||
        decode(st + mode, 4) != 0100400 ||
        decode(st + (mode == 24 ? 16 : 20), mode == 24 ? 8 : 4) != 1 ||
        decode(st + (mode == 24 ? 28 : 24), 4) != (u64)call(GetOwner, 0, 0, 0) ||
        call(Lock, 0, 1 | 4, 0) || call(StatFd, 0, st, 0))
        return 0;
    u64 total = decode(st + 48, 8);
    if (total < minimum || total > maximum || total % multiple)
        return 0;
    size = total;
    return 1;
}
static u32 fetch(void *context, u32 offset, u8 *to, u32 n) {
    (void)context;
    if (offset > size || n > size - offset)
        return 0;
    while (n) {
        long got = sys(AtRead, 0, (long)to, n, offset, 0);
        if (got == -4)
            continue;
        if (got <= 0 || (u64)got > n)
            return 0;
        n -= got;
        offset += got;
        to += got;
    }
    return size;
}
static int agrees(Sha256 *context, const char *hex) {
    static const char digits[] = "0123456789abcdef";
    u8 hash[32];
    sha256_end(context, hash);
    for (unsigned i = 0; i < 32; i++)
        if (hex[2 * i] != digits[hash[i] >> 4] || hex[2 * i + 1] != digits[hash[i] & 15])
            return 0;
    return !hex[64];
}
