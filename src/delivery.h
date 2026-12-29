// Only large verified installations use delivery slots. A receiver gets
// one volume page, read-only, initialized to zero. The broker writes exactly
// the same approved bytes it would send on the pipe. The pipe header is
// still the publication barrier. No worker ever supplies input this way.
static u8 *delivery[Clients], *receiver;
enum { ProtectDelivery = Audit == 0xc000003e ? 10 : 226 };
static int delivery_op(unsigned op) {
    return op == ReadPackage || op == ReadImage;
}
static u8 *delivery_out(int fd) {
    for (unsigned i = 0; i < clients; ++i)
        if (channels[i].reply[1] == fd)
            return delivery[i];
    return 0;
}
static void own_delivery(unsigned slot) {
    for (unsigned i = 0; i < clients; ++i) {
        if (!delivery[i])
            continue;
        if (i == slot) {
            receiver = delivery[i];
            if (call(ProtectDelivery, receiver, VolumeBytes, 1))
                quit(255);
        } else if (call(UnmapHost, delivery[i], VolumeBytes, 0))
            quit(255);
        delivery[i] = 0;
    }
}
