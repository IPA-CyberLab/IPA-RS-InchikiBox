// Private PE import surface of the network service host. The service
// status handle identifies a single port within this session only.
static unsigned package_machine, assigned_request;
static u64 serviceport_api(unsigned id, const u64 *a) {
    if (!network_services || a[0] - GroupStatus >= service_group.count ||
        process_id != guest_pid(group_owner(a[0] - GroupStatus)))
        return error(5);
    unsigned slot = a[0] - GroupStatus;
    ServiceThread *s = service_threads + slot;
    if (!s->thread || s->thread != running || s->stopped || nesting || in_callback)
        return error(5);
    if (id == ApiIbReceiveServiceRequest) {
        if (!a[1] || (u32)a[2] != ServiceRequestBytes)
            return error(87);
        u8 *p = access_at(a[1], ServiceRequestBytes, W);
        Message m = {.op = NetworkReceive, .value = a[0], .n = ServiceRequestBytes};
        if (!rpc(&m)) {
            if (m.c == ~0u)
                return block_until(SERVICE_PORT_WAIT + slot, 0, 0xffffffffu);
            return 0;
        }
        if (m.n != ServiceRequestBytes)
            fail("invalid service request length", m.n);
        if (slot == InstallerPort) {
            package_request = decode(m.data, 4);
            if (m.view > 1 || (m.view && !assigned_package[0]))
                fail("invalid installer assignment", 0);
            assigned_request = m.view ? package_request : 0;
            u32 flags = decode(m.data + 8, 4);
            if (!!(flags & ApplyInstallOption) != !!install_option_units)
                fail("installer property request mode", 0);
            // Preserve the full flags in the service's request bytes.
            // Only validated platform/staging bits reach the loader.
            package_machine = flags & ~ApplyInstallOption;
        }
        memcpy(p, m.data, m.n);
        return 1;
    }
    if (id == ApiIbCompleteServiceRequest) {
        Message m = {
            .op = NetworkComplete, .value = a[0], .a = a[1], .b = a[2], .c = a[3], .view = a[4]};
        u64 result = rpc(&m);
        if (result && slot == InstallerPort)
            package_request = package_machine = assigned_request = 0;
        return result;
    }
    fail("unimplemented service port", id);
}
