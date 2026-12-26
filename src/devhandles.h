// A single exclusive FILE_OBJECT can have several references within the
// client. IDs are never reused. Closing one alias does not cancel another.
enum { DeviceLive = 4 };
static int device_range(u64 h) {
    return h >= DeviceBase + 4 && h <= DeviceBase + 4 * OpenCount && !(h & 3);
}
static u8 *device_handle(u64 h) {
    if (!device_range(h))
        return 0;
    u8 *entry = &bus.flags[(h - DeviceBase) / 4 - 1];
    return *entry & DeviceLive ? entry : 0;
}
static u64 add_device_handle(unsigned flags) {
    if (bus.opened >= OpenCount || flags > Inheritable)
        return 0;
    bus.flags[bus.opened] = DeviceLive | flags;
    bus.refs++;
    return DeviceBase + 4 * ++bus.opened;
}
static unsigned drop_device_handle(u64 h) {
    u8 *entry = device_handle(h);
    if (!entry || (*entry & ProtectClose))
        return 6;
    *entry = 0;
    bus.refs--;
    return 0;
}
static void device_attributes(Message *m) {
    u8 *entry = device_handle(m->value);
    m->value = 0;
    if (!entry)
        m->error = 6;
    else if (m->n || (m->op == CopyHandle ? m->a > 1 : !!(m->a & ~(ProtectClose | Inheritable))))
        m->error = 87;
    else if (m->op == CopyHandle) {
        m->value = add_device_handle(m->a);
        if (!m->value)
            m->error = 4;
    } else {
        *entry = (*entry & ~m->a) | (m->a & m->b);
        m->a = *entry & ~DeviceLive;
        m->value = 1;
    }
    m->n = 0;
}
