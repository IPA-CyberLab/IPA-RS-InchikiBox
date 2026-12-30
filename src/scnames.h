// Each reply contains dense, fixed-size records. The first DWORD is an
// opaque resume position, then nine status DWORDs and two UTF-16 fields.
// The worker converts the fields and constructs its own guest pointers.
enum { ScEnumerateAccess = 4 };
_Static_assert(ScEnumLimit * ScEnumBytes <= FileBytes, "bounded service enumeration");
typedef struct {
    const Name *name, *display;
    const ScProtection *policy;
    const u32 *status;
    unsigned process, deleted;
} ScEntry;
// Slots are stable across filtering, start and stop. The stored record
// and a persistent service started in this broker are the same object.
static unsigned sc_entry_slot(const ScHandle *h) {
    return h->kind == ScStored ? 0 : h->kind == 2 ? 1 : 2 + h->kind - GroupHandle;
}
static int sc_entry(unsigned i, ScEntry *out) {
    static const u32 stopped[7] = {ServiceOwn, ServiceStopped};
    if (!i) {
        if (persistent_service || !saved_service.name.ch[0])
            return 0;
        *out = (ScEntry){&saved_service.name,
                         &saved_service.display,
                         &saved_service.protection,
                         sc_saved_active() ? installing.status : stopped,
                         guest_pid(2),
                         0};
    } else if (i == 1) {
        if (service_group.count || !scm.installed)
            return 0;
        *out = (ScEntry){&scm.name,
                         live_config.display.ch[0] ? &live_config.display : &scm.name,
                         &live_config.protection,
                         scm.status,
                         device_mode ? 0 : guest_pid(1),
                         scm.deleted};
    } else {
        if (i - 2 >= service_group.count)
            return 0;
        SharedService *s = &service_group.entries[i - 2];
        *out = (ScEntry){&s->name, &s->name, 0, s->status, guest_pid(group_owner(i - 2)), 0};
    }
    return 1;
}
// The scoped graph has one own-process job and up to four prerequisites.
// Shared entries have no prerequisites. A reverse lookup therefore has
// at most one result, with no ordering ambiguity or transitive traversal.
static int sc_requires_name(const ScRecord *record, const Name *key) {
    unsigned at = 0;
    while (at + 1 < record->dependency_units) {
        Name name = {0};
        if (sc_next_dependency(record, &at, &name))
            return 0;
        if (name_equal_folded(&name, key))
            return 1;
    }
    return 0;
}
static unsigned service_enumerate(const ScHandle *h, Message *m, unsigned n) {
    int dependents = m->view == ScDependentView;
    ScEntry root;
    if (dependents) {
        if (h->kind < 2)
            return 6;
        unsigned slot = sc_entry_slot(h);
        if (!sc_entry(slot, &root))
            return 6;
        if (h->owner || !(h->access & ScDependentAccess))
            return 5;
        if (m->a || m->c)
            return 87;
    } else {
        if (h->kind != 1)
            return 6;
        if (!(h->access & ScEnumerateAccess))
            return 5;
        if (!m->a || (m->a & ~0x3bu) || m->c > SharedServices + 2 || m->view > 1)
            return 87;
    }
    if (n || !m->b || m->b > 3)
        return 87;
    // No supported service can be assigned to a load-order group.
    unsigned start = m->c ? m->c - 1 : 0;
    unsigned end = dependents ? 2 : m->view ? 0 : service_group.count + 2;
    for (unsigned i = start; i < end; ++i) {
        ScEntry e;
        if (!sc_entry(i, &e) || e.deleted || (!dependents && !(m->a & e.status[0])) ||
            !(m->b & (e.status[1] == ServiceStopped ? 2u : 1u)))
            continue;
        if (dependents && !sc_requires_name(i ? &live_config : &saved_service, root.name))
            continue;
        if (e.policy && !sc_permits(e.policy, h->owner, ScQueryStatus))
            continue;
        unsigned key = units(e.name), display = units(e.display);
        if (!key || key >= NameUnits || !display || display >= NameUnits ||
            m->n >= ScEnumLimit * ScEnumBytes)
            fail("invalid session service entry", i);
        u8 *p = m->data + m->n;
        memset(p, 0, ScEnumBytes);
        encode(p, 4, i + 1);
        for (unsigned j = 0; j < 7; ++j)
            encode(p + 4 + j * 4, 4, e.status[j]);
        if (sc_has_process(e.status[1]))
            encode(p + 32, 4, e.process);
        memcpy(p + 40, e.name->ch, 2 * key);
        memcpy(p + 40 + 2 * NameUnits, e.display->ch, 2 * display);
        m->n += ScEnumBytes;
    }
    m->value = 1;
    return 0;
}
// Name lookup is scoped to this broker and a manager handle owned by
// the requesting process. No host SCM, registry or path is consulted.
static unsigned service_name_lookup(const ScHandle *manager, Message *m, unsigned n) {
    if (manager->kind != 1)
        return 6;
    if (!(manager->access & 1))
        return 5;
    if (m->a > 1 || m->b || m->c || m->view || !n || (n & 1) || n >= NameUnits * 2)
        return 87;
    Name input = {0};
    int reverse = m->a;
    if (reverse ? !sc_display_name(&input, m->data, n) : !parse_units(&input, m->data, n, 0))
        return 123;
    for (unsigned i = 0; i < service_group.count + 2; i++) {
        ScEntry e;
        if (!sc_entry(i, &e) || !name_equal_folded(&input, reverse ? e.display : e.name))
            continue;
        if (e.policy && !sc_permits(e.policy, manager->owner, ScQueryStatus))
            return 5;
        if (e.deleted)
            return 1072;
        const Name *answer = reverse ? e.name : e.display;
        unsigned bytes = 2 * units(answer);
        if (!bytes || bytes >= NameUnits * 2)
            return 13;
        memcpy(m->data, answer->ch, bytes);
        m->n = bytes;
        m->value = 1;
        return 0;
    }
    return 1060;
}
