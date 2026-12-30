// Start the selected Windows service host(s) in slots 1 and optionally 2.
// The application in slot 0 remains behind its start barrier until all
// selected ServiceMain threads are running AND waiting for real work.
enum {
    IpIndex = 1,
    ResolverPort = 0,
    RoutePort,
    ProfilePort,
    ProxyPort,
    NetworkPorts,
    InstallerPort = NetworkPorts,
    SystemPorts,
    ServiceRequestBytes = 272,
    StagePackageFiles = 0x10000,
    SelectPackageFiles = 0x40000,
    ApplyInstallOption = 0x80000,
    NetStarting = 1,
    NetServing,
    NetDraining,
    NetStopped
};
_Static_assert(SystemPorts == (int)SharedServices, "network services");
#define SERVICE_PORT_WAIT 0xfffffffff6000000ul
// A media-only install may run msiserver by itself. Keep all other
// entries stopped and queryable. No guest request can change the set.
static int installer_only, resident_actions;
static unsigned first_host_service(void) {
    return installer_only ? InstallerPort : 0;
}
static struct {
    unsigned phase, ack, ready, installer_started;
    u32 number, active, claimed, installed, requester;
    // Zero or 1 + the other channel. One blocking RPC per process.
    unsigned queued;
    u64 outer_deadline;
} net_host;
static void net_host_ack(unsigned failure) {
    if (failure || (net_host.phase != NetStarting && net_host.phase != NetDraining) || net_host.ack)
        fail("network service handshake", failure);
    net_host.ack = 1;
}
// There is one outstanding control message at a time. The acknowledgement
// and the state transition are independent, and can arrive in either order.
static void net_host_control(unsigned index, unsigned op) {
    SharedService *s = &service_group.entries[index];
    service_group.selected = index;
    net_host.ack = 0;
    if (op == StartEntry) {
        if (s->started)
            fail("duplicate network service start", index);
        s->started = 1;
        s->status[1] = ServiceStarting;
        s->status[6] = 2000;
    } else if (s->status[1] != ServiceRunning || !(s->status[2] & 1))
        fail("network service cannot stop", index);
    unsigned owner = group_owner(index);
    unsigned *released = group_released(owner);
    if (!*released) {
        *released = 1;
        if (!exact(Write, channels[owner].reply[1], "!", 1))
            fail("network service startup", index);
    } else
        scm.control = (index << 8) | op;
    scm.deadline = monotonic() + 10000000000ul;
}
static void net_host_progress(void) {
    if (!net_host.phase) {
        net_host.phase = NetStarting;
        if ((installer_only || split_network) && (!system_services || service_group.count != SystemPorts))
            fail("installer service set", service_group.count);
        net_host_control(first_host_service(), StartEntry);
        return;
    }
    unsigned i = service_group.selected;
    const u32 *status = service_group.entries[i].status;
    if (net_host.phase == NetStarting) {
        if (status[1] == ServiceStopped || status[1] == ServiceStopping)
            fail("network service start failed", i);
        if (!net_host.ack || status[1] != ServiceRunning || !(net_host.ready & (1u << i)))
            return;
        if (i + 1 < service_group.count) {
            net_host_control(i + 1, StartEntry);
            return;
        }
        for (unsigned j = first_host_service(); j < service_group.count; j++)
            if (service_group.entries[j].status[1] != ServiceRunning)
                fail("network service did not stay running", j);
        net_host.phase = NetServing;
        scm.deadline = 0;
        // A dependent service has a second barrier. Its ServiceMain
        // releases the client after reporting its own Running state.
        if (!boot_network && !exact(Write, channels[0].reply[1], "!", 1))
            fail("network client startup", 0);
    } else if (net_host.phase == NetDraining && net_host.ack && status[1] == ServiceStopped) {
        if (status[3] || status[4])
            fail("network service stop failed", i);
        if (i > first_host_service())
            net_host_control(i - 1, 1);
        else {
            net_host.phase = NetStopped;
            scm.deadline = 0;
        }
    } else if (net_host.phase == NetServing) {
        for (unsigned j = first_host_service(); j < service_group.count; j++)
            if (service_group.entries[j].status[1] != ServiceRunning)
                fail("network service prematurely stopped", j);
    }
}
static void net_host_disconnect(unsigned owner) {
    if (!owner) {
        if (net_host.phase != NetServing || net_host.active)
            fail("network client disconnected with outstanding work", net_host.phase);
        net_host.phase = NetDraining;
        net_host_control(service_group.count - 1, 1);
    } else if (net_host.phase != NetStopped || !group_idle())
        fail("network service host disconnected", net_host.phase);
}
static int job_network_allowed(unsigned owner);
// The requester is the broker channel, never a field in the guest message.
// The service host cannot select a destination process,
// replay a completion, acknowledge another service's request, or supply
// variable-length reply data. Original guest pointers never cross this port.
static int ip_route_exists(const Message *m) {
    if (!m->c)
        return !m->n && m->b == __builtin_bswap32(NetLocalAddress);
    return m->c == NetInet6 && m->n == 16 && !m->b && !decode(m->data, 8) &&
           !decode(m->data + 8, 7) && m->data[15] == 1;
}
// The file-only selection request names the single mounted medium and
// contains either '+' (AppSearch), one public property, or both. It
// cannot name a destination directory, action, DLL or host path.
static int stage_option(const u8 *arg, unsigned n) {
    if (!n || n > 106)
        return 0;
    unsigned i = decode(arg, 2) == '+';
    if (i == n)
        return 1;
    unsigned start = i;
    for (; i < n; i++) {
        unsigned v = decode(arg + 2 * i, 2);
        if (v == '=')
            break;
        if (v != '_' && (v < 'A' || v > 'Z') && (i == start || v < '0' || v > '9'))
            return 0;
    }
    if (i == start || i - start > 72 || i + 1 >= n || n - i - 1 > 32)
        return 0;
    for (i++; i < n; i++) {
        unsigned v = decode(arg + 2 * i, 2);
        if (v != '-' && v != '_' && v != '.' && (v < '0' || v > '9') &&
            (v < 'A' || v > 'Z') && (v < 'a' || v > 'z'))
            return 0;
    }
    return 1;
}
// The request holds D:\Package.msi, a zero, up to two distinct public
// boolean properties separated by one space and a second zero. Match
// the entire command again at both ends of the existing 256-byte wire.
enum { OptionUnits = (ServiceRequestBytes - 16 - sizeof(u"D:\\Package.msi")) / 2 - 1 };
static u16 install_option[OptionUnits];
static unsigned install_option_units, second_option;
static int approve_install_option(const char *arg) {
    if (second_option)
        return 0;
    u16 next[74];
    unsigned n = 0;
    while (arg[n]) {
        if (n >= sizeof next / 2)
            return 0;
        next[n] = (u8)arg[n];
        n++;
    }
    if (n < 3 || arg[0] == '+' || arg[n - 2] != '=' ||
        (arg[n - 1] != '0' && arg[n - 1] != '1') ||
        !stage_option((const u8 *)next, n))
        return 0;
    // Do not reinterpret installer control properties as application
    // switches. Maintenance, transforms and target paths use other APIs.
    static const char *const controls[] = {
        "ACTION", "ALLUSERS", "MSIINSTALLPERUSER", "TARGETDIR", "ROOTDRIVE", "INSTALLLEVEL",
        "ADDLOCAL", "REMOVE", "REINSTALL", "REINSTALLMODE", "ADDSOURCE", "ADVERTISE",
        "ADDDEFAULT", "COMPADDLOCAL", "COMPADDSOURCE", "COMPADDDEFAULT", "FILEADDLOCAL",
        "FILEADDSOURCE", "FILEADDDEFAULT", "TRANSFORMS", "PATCH", "REBOOT", "REBOOTPROMPT"};
    for (unsigned i = 0; i < sizeof controls / sizeof *controls; ++i) {
        unsigned j = 0;
        while (j < n - 2 && arg[j] == controls[i][j])
            ++j;
        if (j == n - 2 && !controls[i][j])
            return 0;
    }
    if (install_option_units) {
        if (install_option_units + 1 + n > OptionUnits)
            return 0;
        unsigned i = 0;
        if (n == install_option_units) {
            while (i < n - 2 && next[i] == install_option[i])
                ++i;
            if (i == n - 2)
                return 0;
        }
        install_option[install_option_units++] = ' ';
        second_option = install_option_units;
    }
    memcpy(install_option + install_option_units, next, n * 2);
    install_option_units += n;
    return 1;
}
static int approved_install_option(const u8 *arg, unsigned n) {
    if (!install_option_units || n != install_option_units)
        return 0;
    for (unsigned i = 0; i < n; ++i)
        if (decode(arg + i * 2, 2) != install_option[i])
            return 0;
    return 1;
}
static int package_option_request(const Message *m) {
    static const u16 medium[] = u"D:\\Package.msi";
    if (!media_path || 2 * m->b != sizeof medium)
        return 0;
    for (unsigned i = 0; i < m->b; i++)
        if (decode(m->data + 2 * i, 2) != medium[i])
            return 0;
    unsigned n = m->n / 2 - m->b - 1;
    const u8 *arg = m->data + sizeof medium;
    if (m->c & ApplyInstallOption)
        return !(m->c & (StagePackageFiles | SelectPackageFiles)) && approved_install_option(arg, n);
    return (m->c & StagePackageFiles) && stage_option(arg, n);
}
static int request_valid(const Message *m) {
    if (m->op == ResolveDns) {
        if (m->n < 2 || m->n > DnsNameLimit || m->data[m->n - 1])
            return 0;
        for (unsigned i = 0; i + 1 < m->n; i++)
            if (!m->data[i] || m->data[i] >= 128)
                return 0;
        return 1;
    }
    if (m->op == NetworkQuery && m->a == InstallerPort) {
        unsigned machine = m->c & ~(StagePackageFiles | SelectPackageFiles | ApplyInstallOption);
        if (installer_only && (m->c & (StagePackageFiles | SelectPackageFiles)))
            return 0;
        if (!!install_option_units != !!(m->c & ApplyInstallOption))
            return 0;
        if ((m->c & StagePackageFiles) && (machine_install() || !archive_capacity || !media_path))
            return 0;
        // Two nonempty terminated UTF-16 strings: package and target or selection.
        if (!system_services || m->n > ServiceRequestBytes - 16 || m->n < 8 || (m->n & 1) ||
            m->b < 2 || m->b > m->n / 2 - 2 || (machine != 0x8664 && machine != 0xaa64))
            return 0;
        for (unsigned j = 0; j < m->n / 2; j++)
            if ((!decode(m->data + 2 * j, 2)) != (j + 1 == m->b || j + 1 == m->n / 2))
                return 0;
        return !(m->c & (SelectPackageFiles | ApplyInstallOption)) || package_option_request(m);
    }
    if (m->op == NetworkQuery && m->a == RoutePort)
        return (!m->c && !m->n) || (m->c == NetInet6 && m->n == 16);
    return m->op == NetworkQuery && !m->n && m->a > RoutePort && m->a < NetworkPorts;
}
static int network_caller(unsigned owner, const Message *m) {
    if (!owner)
        return 1;
    return job_network_allowed(owner) &&
           (m->op == ResolveDns || (m->op == NetworkQuery && m->a < NetworkPorts));
}
static Message *network_request(unsigned index) {
    unsigned i = net_host.requester;
    if (i != 0 && i != 2)
        fail("invalid network requester", i);
    Message *q = &channels[i].pending;
    if (!network_caller(i, q) || !request_valid(q) ||
        (q->op == ResolveDns ? ResolverPort : q->a) != index)
        fail("lost network request", index);
    return q;
}
static int net_host_submit(unsigned owner, Message *m) {
    if (!network_services || !network_caller(owner, m) || net_host.phase != NetServing ||
        !request_valid(m)) {
        m->value = m->op == ResolveDns ? 123 : 87;
        m->n = 0;
        return 0;
    }
    if (installer_only && (m->op != NetworkQuery || m->a != InstallerPort)) {
        m->value = 1062; // ERROR_SERVICE_NOT_ACTIVE
        m->n = 0;
        return 0;
    }
    // Resident action DLLs share a process only for one transaction.
    // A later client request must start a fresh isolated service host.
    if (resident_actions && net_host.installer_started) {
        m->value = 170;
        m->n = 0;
        return 0;
    }
    // While one synchronous request is running, the only other caller
    // may wait in its own channel. Never queue an installer transaction.
    if (net_host.active) {
        if (!boot_network || net_host.queued || net_host.requester == owner ||
            net_host.active > NetworkPorts ||
            (m->op == NetworkQuery && m->a == InstallerPort)) {
            m->value = 170; // ERROR_BUSY
            m->n = 0;
            return 0;
        }
        net_host.queued = owner + 1;
        return 1;
    }
    if (net_host.number == 0xffffffffu)
        fail("network service sequence exhausted", owner);
    net_host.installed = 0;
    net_host.number++;
    net_host.active = 1 + (m->op == ResolveDns ? ResolverPort : m->a);
    if (net_host.active == InstallerPort + 1)
        net_host.installer_started = 1;
    net_host.requester = owner;
    net_host.outer_deadline = owner ? scm.deadline : 0;
    u64 limit = monotonic() + 5000000000ul;
    if (!net_host.outer_deadline || limit < net_host.outer_deadline)
        scm.deadline = limit;
    return 1;
}
static int port_ready(unsigned index) {
    return service_group.entries[index].status[1] != ServiceRunning ||
           (net_host.active == index + 1 && !net_host.claimed);
}
static unsigned net_host_receive(unsigned index, Message *m, unsigned capacity) {
    if (capacity != ServiceRequestBytes)
        return 87;
    if (service_group.entries[index].status[1] != ServiceRunning)
        return 995;
    net_host.ready |= 1u << index;
    if (!port_ready(index)) {
        m->c = ~0u;
        return 0;
    }
    const Message *q = network_request(index);
    memset(m->data, 0, ServiceRequestBytes);
    encode(m->data, 4, net_host.number);
    encode(m->data + 4, 4, index ? q->b : q->a);
    encode(m->data + 8, 4, index ? q->c : q->b);
    encode(m->data + 12, 4, q->n);
    memcpy(m->data + 16, q->data, q->n);
    net_host.claimed = 1;
    // Private reply metadata, never copied from a client's request or
    // included in ServiceRequestBytes. Recheck the actual storage lease.
    m->view = index == InstallerPort && assigned_package[0] && machine_install() &&
              media_fd >= 0 && !(q->c & (StagePackageFiles | SelectPackageFiles)) &&
              service_read_allowed(1, net_host.number);
    m->value = 1;
    m->n = ServiceRequestBytes;
    return 0;
}
static void report_query_policy(unsigned result);
static unsigned net_host_complete(unsigned index, Message *m, unsigned n) {
    if (n || net_host.active != index + 1 || !net_host.claimed || m->a != net_host.number)
        return 87;
    Message *q = network_request(index);
    u32 status = m->b, value = m->c, detail = m->view;
    if (index == InstallerPort && (value || detail || (!status != !!net_host.installed)))
        return 13;
    if (!status) {
        if (index == ResolverPort) {
            unsigned type = dns_record_type(value);
            if (!dns_key_matches(value, (const char *)q->data) ||
                (q->a != type && q->a != DnsTypeAny) || detail > DnsLife ||
                ((value == DnsStation || value == DnsStation6) && (q->b & DnsSkipLocal)) ||
                (q->b & DnsWire))
                return 13;
            q->a = value;
            q->b = detail;
            q->c = type;
        } else {
            if ((index == RoutePort && (value != IpIndex || detail || !ip_route_exists(q))) ||
                (index == ProfilePort && value > 5) ||
                (index == ProxyPort && value != 1))
                return 13;
            q->a = value;
        }
    }
    if (index == InstallerPort) {
        report_query_policy(status);
        release_installer_handles();
    }
    q->value = status;
    q->n = 0;
    net_host.active = net_host.claimed = 0;
    scm.deadline = net_host.outer_deadline;
    net_host.outer_deadline = 0;
    unsigned owner = net_host.requester;
    net_host.requester = 0;
    respond(&channels[owner]);
    if (net_host.queued) {
        unsigned waiting = net_host.queued - 1;
        net_host.queued = 0;
        if ((waiting != 0 && waiting != 2) || waiting == owner ||
            !net_host_submit(waiting, &channels[waiting].pending))
            fail("lost queued network request", waiting);
    }
    m->value = 1;
    return 0;
}
// The optional peer can service the local network ports, build its
// thread list, use the private DNS model and wait for work. It has no
// interface to the volume, installer media, events, sockets or stdio.
static int peer_operation(unsigned op) {
    return op == Diagnostic || op == Timestamp || op == FileTimeNow ||
           op == WaitBatch || op == PublishThread || op == RetireThread ||
           (op >= ScName && op <= ScAcknowledge) || op == NetworkReceive ||
           op == NetworkComplete || op == ResolveDns;
}
// Waiting for all four ports and their dispatcher is a passive state.
// No command may be queued. Only the broker can wake this worker.
static int peer_parked(void) {
    if (!split_network || service_clients() != install_participants() || !service_group.peer_connected || scm.control ||
        !channels[peer_slot()].pid || net_host.phase != NetServing)
        return 0;
    const Message *wait = &channels[peer_slot()].pending;
    if (wait->op != WaitBatch || wait->n != (NetworkPorts + 1) * 16 || wait->a || wait->c)
        return 0;
    unsigned mask = 0;
    for (unsigned i = 0; i < wait->n; i += 16) {
        u64 id = decode(wait->data + i, 8);
        if (decode(wait->data + i + 8, 8) != ~0ul)
            return 0;
        if (id == CONTROL_WAIT)
            mask |= 1u << NetworkPorts;
        else if (id - SERVICE_PORT_WAIT < NetworkPorts)
            mask |= 1u << (id - SERVICE_PORT_WAIT);
        else
            return 0;
    }
    return mask == (1u << (NetworkPorts + 1)) - 1;
}
static void net_host_worker(unsigned owner, Message *m) {
    u64 index = m->value - GroupStatus;
    unsigned capacity = m->n;
    m->n = m->value = 0;
    unsigned code = 5;
    if (network_services && index < service_group.count && group_owner(index) == owner &&
        service_group.entries[index].registered)
        code = m->op == NetworkReceive ? net_host_receive(index, m, capacity)
                                       : net_host_complete(index, m, capacity);
    if (code)
        m->error = code;
}
