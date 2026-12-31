// Marshal bounded values only. The broker associates the request with
// the process by its dedicated pipe, never by a guest-supplied PID.
static u32 io_notices, port_held, pending_io;
static void (*collect_notices)(int poll);
// A cached empty nonblocking poll expires on the next operation unless
// the broker renews it on a passive call. Never retain a wakeup.
static u64 idle_waits;
static unsigned idle_runnable;
static u64 rpc(Message *m) {
    u64 keep = idle_waits;
    idle_waits = 0;
    unsigned op = m->op, n = m->n;
    int passive = keep && !pending_io && !io_notices && passive_rpc(op) && !m->inherit;
    if (passive)
        m->inherit = 1;
    if (op == ProcessInfo && m->a == QueryProcessTimes)
        n = 32;
    // Compact wait requests can carry all IDs in the fixed header.
    // The scheduler checks the exact number of returned status pairs.
    if (op == WaitBatch && m->value)
        n = 8 * ThreadLimit;
    if (op == ReadTasks)
        n = ImageUnits * 2;
    if (op == SessionAtom || op == ClipFormatName)
        n = AtomBytes;
    if (op == ClipFormats)
        n = 4 * ClipFormatLimit;
    if (op == ReadUdpState)
        n = UdpStateBytes;
    if (op == ReadNetTotals)
        n = NetTotalBytes;
    if (op == DigestDisk)
        n = 32;
    if (op == QueryProduct)
        n = m->a ? ProductBytes + LinkStates + LinkLimit + LinkHeader : ProductBytes;
    if (op == LogRead)
        n = FileBytes;
    if (op == ScReceive)
        n = ScNoticeBytes;
    if (op == ScControl && m->view)
        n = 36;
    if (op == ScLookup)
        n = 2 * (NameUnits - 1);
    if (op == ScEnumerate)
        n = ScEnumLimit * ScEnumBytes;
    if (op == ScConfig)
        n = m->a < FileBytes ? m->a : FileBytes;
    if (op == VolumeInfo)
        n = 16;
    if (op == FileDetails || op == PathDetails)
        n = DetailsName + NameUnits * 2;
    // A submitted read already paid for the maximum possible reply.
    if (op == FileProtection || op == ScanFolder || op == QueryDirectory || op == CollectRequest)
        n = FileBytes;
    if (op == ReadAttributes)
        n = DiskStatBytes;
    if (op == DeviceControl || op == NativeDevice)
        n = m->b;
    if (op == InspectPopup && m->a == 1)
        n = PopupInfoBytes;
    if (op == ReadGuiThread && m->c == 1)
        n = CaretBytes;
    if (op == ReadCaption)
        n = WindowLabelBytes;
    if (op == IdentityCatalog)
        n = DirectoryBytes;
    if (op == ShareCatalog)
        n = ShareBytes;
    if (op == ListWindows)
        n = 4 * PopupListCapacity;
    if (op == ReceiveWindow)
        n = 16 + WindowPayload;
    if (op == ReadValueInfo || op == IndexValue)
        n = ValueBytes + NameUnits * 2;
    if (op == ReadKeyInfo || op == IndexKey)
        n = KeySummaryBytes + NameUnits * 2;
    if (op == QueryValue)
        n = m->c && m->a < ValueBytes ? m->a : m->c ? ValueBytes : 0;
    m->error = last_error;
    if (!packet(Write, requests[1], m, 0) || !packet(Read, replies[0], m, 1) || m->op != op ||
        m->n > n)
        fail("IPC transport", op);
    if (passive) {
        if (m->inherit == 1 && !m->notices)
            idle_waits = keep;
        m->inherit = 0;
    }
    port_held = m->notices >> RequestLimit;
    m->notices &= RequestMask;
    if (m->notices & (m->notices - 1))
        fail("invalid completion mask", m->notices);
    io_notices |= m->notices;
    last_error = m->error;
    return m->value;
}
static void name_argument(Message *m, u64 path) {
    if (!path && m->op == OpenEvent)
        return;
    for (unsigned i = 0; i < NameUnits; i++) {
        unsigned c = load(path + i * 2, 2);
        if (!c) {
            if (!i)
                fail("empty object name", path);
            m->n = 2 * i;
            return;
        }
        encode(m->data + 2 * i, 2, c);
    }
    fail("long object name", path);
}
