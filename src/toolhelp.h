// PROCESSENTRY32W, PROCESSENTRY32 and THREADENTRY32 have Windows
// layouts on both guest ISAs, regardless of the broker's native ABI.
static u64 toolhelp_api(unsigned id, const u64 *a) {
    if (id == ApiCreateToolhelp32Snapshot) {
        // Process and thread snapshots ignore the process ID parameter.
        Message capture = {.op = CaptureTasks, .a = (u32)a[0]};
        u64 handle = rpc(&capture);
        return handle ? handle : ~0ul;
    }
    int thread = id == ApiThread32First || id == ApiThread32Next;
    int wide = id == ApiProcess32FirstW || id == ApiProcess32NextW;
    int first = id == ApiThread32First || id == ApiProcess32FirstW || id == ApiProcess32First;
    unsigned size = thread ? 28 : wide ? 568 : 304;
    if (!a[1] || load(a[1], 4) < size)
        return error(24);
    u8 *out = access_at(a[1], size, W);
    Message m = {
        .op = ReadTasks, .value = a[0], .a = thread ? ListThreads : ListProcesses, .b = first};
    if (!rpc(&m))
        return 0;
    if ((m.n & 1) || m.n >= 2 * ImageUnits || (thread && m.n))
        fail("invalid task record", m.n);
    memset(out, 0, size);
    encode(out, 4, size);
    encode(out + 8, 4, m.a);
    if (thread) {
        encode(out + 12, 4, m.b);
        encode(out + 16, 4, 8); // normal priority class, normal thread
    } else {
        encode(out + 28, 4, m.c);
        encode(out + 32, 4, m.b);
        encode(out + 36, 4, 8);
        if (wide)
            memcpy(out + 44, m.data, m.n);
        else {
            unsigned bytes = 0;
            for (unsigned i = 0; i < m.n;) {
                unsigned used;
                u32 c = decode_utf16(m.data + i, (m.n - i) / 2, &used);
                u8 part[2];
                unsigned n = encode_sjis(c, part);
                if (!n) {
                    part[0] = '?';
                    n = 1;
                }
                if (bytes + n >= ImageUnits)
                    break;
                memcpy(out + 44 + bytes, part, n);
                bytes += n;
                i += used * 2;
            }
        }
    }
    return 1;
}
