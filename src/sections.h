// Broker-private storage. A handle and a mapped view are independent
// references. Unmapping an address does not close any handles.
typedef struct {
    Section *section;
    unsigned length, rights;
} BrokerView;
static Section sections[8];
static BrokerView views[Clients][ViewCount];
static struct {
    unsigned owner, slot, start, length;
    u64 deadline;
} grant;
static Section *find_section(const Name *name) {
    for (unsigned i = 0; i < sizeof sections / sizeof *sections; i++)
        if (sections[i].refs && name->ch[0] && same_name(&sections[i].name, name))
            return &sections[i];
    return 0;
}
// Keep section access bits separate from the effective page protections.
static u32 section_rights(u32 flags) {
    if (flags == 0x000f001f)
        return 6;
    return flags == 2 || flags == 4 || flags == 6 ? flags : 0;
}
static u32 open_section(Handle *h, const Name *name, Message *m) {
    int create = m->op == CreateSection;
    if (create) {
        if ((m->a != 2 && m->a != 4) || !m->b || m->b > FileBytes)
            return 87;
    } else if (!name->ch[0] || !section_rights(m->a))
        return 87;
    for (unsigned i = 0; name->ch[0] && i < SyncCount; i++)
        if (objects[i].refs && same_name(&objects[i].name, name))
            return 6;
    Section *section = find_section(name);
    if (!section) {
        if (!create)
            return 2;
        for (unsigned i = 0; i < sizeof sections / sizeof *sections; i++)
            if (!sections[i].refs) {
                section = &sections[i];
                break;
            }
        if (!section)
            return 8;
        *section = (Section){.name = *name, .size = m->b, .protection = m->a};
        m->error = 0;
    } else if (create)
        m->error = 183;
    section->refs++;
    section->handles++;
    h->section = section;
    h->rights = create ? 6 : section_rights(m->a);
    return 0;
}
static void release_view(BrokerView *v) {
    if (v->section) {
        v->section->refs--;
        *v = (BrokerView){0};
    }
}
static void close_views(unsigned owner) {
    if (grant.owner == owner + 1)
        grant.owner = 0;
    for (unsigned i = 0; i < ViewCount; i++)
        release_view(&views[owner][i]);
}
static void section_mapping(unsigned owner, Message *m) {
    u64 id = m->value;
    m->value = m->n = 0;
    if (m->op == UnmapSection) {
        if (!id || id > ViewCount || !views[owner][id - 1].section)
            m->error = 487;
        else {
            release_view(&views[owner][id - 1]);
            m->value = 1;
        }
        return;
    }
    Handle *h = lookup(owner, id);
    if (!h || !h->section) {
        m->error = 6;
        return;
    }
    Section *s = h->section;
    u32 access = section_rights(m->a);
    int writing = !!(access & 2);
    if (!access || m->b > s->size) {
        m->error = 87;
        return;
    }
    if (!(h->rights & (writing ? 2 : 6)) || (writing && s->protection != 4)) {
        m->error = 5;
        return;
    }
    for (unsigned i = 0; i < ViewCount; i++) {
        BrokerView *v = &views[owner][i];
        if (!v->section) {
            s->refs++;
            v->section = s;
            m->a = v->length = m->b ? m->b : s->size;
            m->b = v->rights = writing ? 3 : 1;
            m->value = i + 1;
            return;
        }
    }
    m->error = 8;
}
// One outstanding instruction, tied to the pipe that acquired the range.
// Byte bounds and write permissions are rechecked at commit in the broker.
static int acquire_view(unsigned owner, Message *m, u64 deadline) {
    if (grant.owner || !m->value || m->value > ViewCount || !m->n || m->n > ViewTransfer)
        return 0;
    BrokerView *v = &views[owner][m->value - 1];
    if (!v->section || m->a >= v->length || m->n > v->length - m->a)
        return 0;
    grant.owner = owner + 1;
    grant.slot = m->value;
    grant.start = m->a;
    grant.length = m->n;
    grant.deadline = deadline;
    memcpy(m->data, v->section->bytes + m->a, m->n);
    m->a = v->section->revision;
    return 1;
}
static int finish_view(unsigned owner, Message *m) {
    if (grant.owner != owner + 1 || m->value != grant.slot || m->a > grant.length ||
        m->n > grant.length - m->a)
        return 0;
    BrokerView *v = &views[owner][grant.slot - 1];
    if (m->n) {
        if (!(v->rights & 2))
            return 0;
        memcpy(v->section->bytes + grant.start + m->a, m->data, m->n);
        v->section->revision++;
    }
    grant.owner = 0;
    m->n = 0;
    return 1;
}
