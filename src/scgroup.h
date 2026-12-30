// A shared-process service host occupies the same isolated worker slot
// as a dedicated service. Only the trusted launcher can create this list.
// service_mode is exclusive with drivers, desktops, and child launching.
enum {
    GroupHandle = 3,
    SharedProcess = 32,
    StartEntry = 0x10,
    GroupStatus = ScStatusHandle + 0x100
};
typedef struct {
    Name name;
    unsigned started, registered;
    u32 status[7];
} SharedService;
static struct {
    SharedService entries[SharedServices];
    unsigned count, selected;
    unsigned peer_released, peer_connected;
} service_group;
// A single isolated peer hosts all four network services in the split profile.
// The launcher supplies both PE files. Neither worker selects a port,
// displaces the other's dispatcher or starts a new process.
static unsigned group_owner(unsigned index) {
    return split_network && index < SharedServices - 1 ? peer_slot() : 1;
}
static int group_channel(unsigned owner) {
    return owner == 1 || (split_network && owner == peer_slot());
}
static unsigned *group_released(unsigned owner) {
    return owner == peer_slot() ? &service_group.peer_released : &scm.released;
}
static unsigned *group_connected(unsigned owner) {
    return owner == peer_slot() ? &service_group.peer_connected : &scm.connected;
}
static unsigned group_index(const Name *name) {
    for (unsigned i = 0; i < service_group.count; ++i)
        if (name_equal_folded(&service_group.entries[i].name, name))
            return i;
    return SharedServices;
}
static void configure_group(const char *names) {
    for (;;) {
        if (service_group.count == (system_services ? SharedServices : 4))
            fail("shared service count", service_group.count + 1);
        SharedService *s = &service_group.entries[service_group.count];
        Message m = {0};
        while (*names && *names != ',') {
            if (m.n >= 2 * (NameUnits - 1) || (u8)*names >= 128)
                fail("invalid shared service name", service_group.count);
            m.data[m.n] = *names++;
            m.n += 2;
        }
        if (!m.n || !parse_name(&s->name, &m, 0) || group_index(&s->name) != SharedServices)
            fail("invalid or repeated shared service name", service_group.count);
        s->status[0] = SharedProcess;
        s->status[1] = ServiceStopped;
        service_group.count++;
        if (!*names)
            return;
        names++;
    }
}
static int group_idle(void) {
    for (unsigned i = 0; i < service_group.count; i++)
        if (service_group.entries[i].status[1] != ServiceStopped)
            return 0;
    return 1;
}
static unsigned group_open(unsigned owner, unsigned slot, const Name *name, Message *m) {
    unsigned index = group_index(name);
    if (index == SharedServices)
        return 1060;
    if (m->a & (network_services ? ~5u : ~0xb5u))
        return 5;
    m->value = sc_assign(owner, slot, GroupHandle + index, m->a);
    return 0;
}
static unsigned group_action(const ScHandle *h, Message *m, unsigned n, int *defer) {
    unsigned index = h->kind - GroupHandle;
    if (index >= service_group.count)
        return 6;
    SharedService *s = &service_group.entries[index];
    if (m->op == ScQuery) {
        if (!(h->access & 4))
            return 5;
        if (n != 28 && n != 36)
            return 87;
        sc_write_status(m, n, s->status);
        if (n == 36 && s->status[1] == ServiceRunning)
            encode(m->data + 28, 4, guest_pid(group_owner(index)));
        m->value = 1;
        return 0;
    }
    if (scm.deadline || scm.control)
        return 1061;
    if (m->op == ScStart) {
        if (!(h->access & 16))
            return 5;
        if (s->status[1] != ServiceStopped)
            return 1056;
        // Stopped entries can only be re-used with a new service host.
        if (s->started || (scm.released && (!scm.connected || group_idle())))
            return 50;
        unsigned err = sc_start_parameters(m, n);
        if (err)
            return err;
        s->started = 1;
        s->status[1] = ServiceStarting;
        s->status[6] = 2000;
        if (!scm.released) {
            scm.released = 1;
            if (!exact(Write, channels[1].reply[1], "!", 1))
                fail("shared service handshake", 0);
        } else
            scm.control = (index << 8) | StartEntry;
    } else if (m->op == ScControl) {
        if (n != 28 || (m->a != 1 && m->a != 4))
            return 1052;
        if (!(h->access & (m->a == 1 ? 32 : 128)))
            return 5;
        if (s->status[1] == ServiceStopped)
            return 1062;
        if (s->status[1] != ServiceRunning || !s->registered)
            return 1061;
        if (m->a == 1 && !(s->status[2] & 1))
            return 1052;
        scm.control = (index << 8) | m->a;
    } else
        return 5;
    service_group.selected = index;
    scm.deadline = monotonic() + 30000000000ul;
    *defer = 1;
    return 0;
}
static unsigned group_worker(unsigned owner, Message *m, unsigned n) {
    if (!group_channel(owner) || !*group_released(owner))
        return 1063;
    unsigned *connected = group_connected(owner);
    int selected = group_owner(service_group.selected) == owner;
    if (m->op == ScName) {
        if (!selected || m->a >= service_group.count || group_owner(m->a) != owner)
            return 87;
        if (*connected && (!m->view || m->a != service_group.selected || !scm.issued ||
                           scm.control != ((m->a << 8) | StartEntry)))
            return 87;
        unsigned slot = m->view ? service_group.selected : m->a;
        if (slot >= service_group.count ||
            (m->view && service_group.entries[slot].status[1] != ServiceStarting))
            return 1063;
        m->b = service_group.count;
        m->c = service_group.selected;
        return sc_name_reply(m, n, &service_group.entries[slot].name, !network_services);
    }
    if (m->op == ScDispatch) {
        if (*connected || !selected || !scm.deadline)
            return 1056;
        *connected = 1;
        sc_complete(0);
        m->value = 1;
        return 0;
    }
    if (!*connected)
        return 1063;
    if (m->op == ScAcknowledge) {
        if (!selected || !scm.issued || !scm.control || m->b != service_group.selected)
            return 87;
        if ((scm.control & 255) == StartEntry && m->a) {
            SharedService *s = &service_group.entries[m->b];
            s->status[1] = ServiceStopped;
            s->status[3] = m->a;
            s->status[6] = 0;
        }
        scm.issued = scm.control = 0;
        sc_complete(m->a);
        m->value = 1;
        return 0;
    }
    if (m->op == ScRegister) {
        Name name = {0};
        Message arg = {.n = n};
        if (n > sizeof arg.data)
            return 87;
        memcpy(arg.data, m->data, n);
        if (!parse_name(&name, &arg, 0))
            return 123;
        unsigned i = group_index(&name);
        if (i >= service_group.count || group_owner(i) != owner)
            return 1083;
        SharedService *s = &service_group.entries[i];
        if (s->registered)
            return 1056;
        if (!s->started || s->status[1] != ServiceStarting)
            return 1063;
        s->registered = 1;
        m->value = GroupStatus + i;
        return 0;
    }
    if (m->op != ScReport || n != 28 || m->value - GroupStatus >= service_group.count ||
        group_owner(m->value - GroupStatus) != owner)
        return 6;
    SharedService *s = &service_group.entries[m->value - GroupStatus];
    if (!s->registered || s->status[1] == ServiceStopped)
        return 6;
    u32 next[7];
    for (unsigned j = 0; j < 7; j++)
        next[j] = decode(m->data + 4 * j, 4);
    if (next[0] != SharedProcess || next[1] < 1 || next[1] > 4 || (next[2] & ~1u) ||
        (next[1] == ServiceStarting && s->status[1] != ServiceStarting) ||
        (next[1] == ServiceRunning && s->status[1] == ServiceStopping) ||
        (next[1] != ServiceRunning && next[2]))
        return 87;
    memcpy(s->status, next, 28);
    m->value = 1;
    return 0;
}
static void group_exit(void) {
    for (unsigned i = 0; i < service_group.count; i++) {
        SharedService *s = &service_group.entries[i];
        if (s->status[1] != ServiceStopped) {
            s->status[1] = ServiceStopped;
            s->status[2] = 0;
            s->status[3] = 1067;
        }
    }
    scm.connected = scm.control = scm.issued = 0;
    if (scm.deadline)
        sc_complete(1067);
}
