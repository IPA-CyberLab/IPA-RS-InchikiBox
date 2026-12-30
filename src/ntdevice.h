// The native path has two distinct outcomes. A rejected request leaves
// the caller's IO_STATUS_BLOCK intact. Once a driver has completed an IRP,
// publish its NTSTATUS and byte count, including private driver errors.
static u32 native_device(unsigned major, const u64 *a) {
    int flush = major == IrpFlush;
    if (!flush && (a[2] || a[3]))
        return NtUnsupported;
    u64 event = flush ? 0 : a[1];
    if (event && !object_number(event))
        return NtBadHandle;
    u64 iosb = flush ? a[1] : a[4];
    if (!iosb)
        return NtFault;
    access_at(iosb, 16, W);
    u64 input = 0, output = 0;
    Message m = {.op = NativeDevice, .value = a[0], .c = major, .device_event = event};
    if (major == IrpControl) {
        m.a = a[5];
        input = a[6];
        m.n = a[7];
        output = a[8];
        m.b = a[9];
    } else if (!flush) {
        if (a[8])
            return NtUnsupported;
        u64 offset = a[7] ? load(a[7], 8) : ~1ul;
        m.a = offset;
        m.offset_high = offset >> 32;
        if (major == IrpRead) {
            output = a[5];
            m.b = a[6];
        } else {
            input = a[5];
            m.n = a[6];
        }
    }
    unsigned received = m.b, limit = major == IrpWrite ? m.n : m.b;
    if (m.n > Chunk || m.b > Chunk)
        return NtBadParameter;
    if ((m.n && !input) || (m.b && !output))
        return NtFault;
    if (m.n) {
        io_buffer(input, m.n, R);
        copy_buffer(input, m.data, m.n, R);
    }
    if (m.b)
        io_buffer(output, m.b, W);
    if (!rpc(&m))
        return native_error(m.error);
    if (m.b > limit || m.n > received || m.n != (major == IrpWrite ? 0 : m.b) || (m.a && m.b))
        fail("native device completion size", m.b);
    if (m.n)
        copy_buffer(output, m.data, m.n, W);
    return native_result(iosb, m.a, m.b);
}
