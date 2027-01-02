// Only large verified installations use delivery slots. A receiver gets
// a read-only region initialized to zero. The deferred program and
// the service each get a verifier frame. The installer gets a volume page. The broker
// supplies only data approved for that receiver. The pipe header is
// still the publication barrier. No worker ever supplies input this way.
static u8 *delivery[Clients], *receiver;
// An anonymous shared host page, allocated only for the approved installer.
static u32 *poll_permission;
static unsigned delivery_size[Clients], receiver_size;
enum { ProtectDelivery = Audit == 0xc000003e ? 10 : 226 };
static int delivery_op(unsigned op) {
    return op == ReadPackage || op == ReadImage || op == ReadMedia;
}
static u8 *delivery_buffer(Message *m) {
    if (!delivery_op(m->op))
        return 0;
    if (m->op == ReadMedia)
        return m->n <= sizeof m->data ? m->data : 0;
    return m->n <= VolumeBytes ? transfer_bytes : 0;
}
static u8 *delivery_out(int fd) {
    for (unsigned i = 0; i < clients; ++i)
        if (channels[i].reply[1] == fd)
            return delivery[i];
    return 0;
}
// Separate untrusted input. Only the installer may fill this scratch
// frame. Its owner can never write into a delivery or verifier page.
static u8 *submission;
static unsigned submission_size;
static long allocate_poll_permission(void) {
    long p = sys(Map, 0, sizeof *poll_permission, 3, 0x21, -1);
    if (p > 0)
        poll_permission = (u32 *)p;
    return p;
}
static void own_delivery(unsigned slot) {
    if (poll_permission) {
        if (slot == 1) {
            if (call(ProtectDelivery, poll_permission, sizeof *poll_permission, 1))
                quit(255);
        } else {
            if (call(UnmapHost, poll_permission, sizeof *poll_permission, 0))
                quit(255);
            poll_permission = 0;
        }
    }
    if (submission && slot != 1) {
        if (call(UnmapHost, submission, submission_size, 0))
            quit(255);
        submission = 0;
        submission_size = 0;
    }
    for (unsigned i = 0; i < clients; ++i) {
        if (!delivery[i])
            continue;
        if (i == slot) {
            receiver = delivery[i];
            receiver_size = delivery_size[i];
            if (call(ProtectDelivery, receiver, receiver_size, 1))
                quit(255);
        } else if (call(UnmapHost, delivery[i], delivery_size[i], 0))
            quit(255);
        delivery[i] = 0;
        delivery_size[i] = 0;
    }
}
