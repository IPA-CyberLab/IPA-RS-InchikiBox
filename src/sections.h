// Broker-private storage. A handle and a mapped view are independent
// references. Unmapping an address does not close any handles.
typedef struct {
    Section *section;
    unsigned length, rights;
} BrokerView;
static Section sections[SectionLimit];
typedef struct {
    u8 bytes[SectionLimit][ViewStep];
} SectionStore;
static SectionStore *section_store;
enum { NtSectionRights = 0x80000000u, MapSizeError = 1, MapProtectionError = 2 };
static int mapped_file(const MemoryFile *f, int writable) {
    for (unsigned i = 0; i < sizeof sections / sizeof *sections; i++) {
        const Section *s = &sections[i];
        if (s->refs && s->file == f && (!writable || s->protection == 4))
            return 1;
    }
    return 0;
}
static void drop_section(Section *s) {
    if (!--s->refs)
        s->file = 0;
}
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
static u32 open_section(unsigned owner, Handle *h, const Name *name, Message *m, u64 backing) {
    int create = m->op == CreateSection;
    MemoryFile *file = 0;
    // A native caller specifies desired rights independently of the
    // maximum page protection. Keep those bits with the handle.
    if (m->c && (!create || !(m->c & NtSectionRights) || (m->c & ~(NtSectionRights | 6u))))
        return 87;
    if (create) {
        if ((m->a != 2 && m->a != 4) || (!backing && !m->b) ||
            m->b > (backing ? VolumeBytes : ViewStep))
            return 87;
        if (backing) {
            Handle *source = lookup(owner, backing);
            if (!source || !source->file)
                return 6;
            file = source->file;
            if (file->directory || file->pending || delete_armed(file) || !(source->rights & 1) ||
                (m->a == 4 && (!(source->rights & 2) || file->image_owners)))
                return 5;
        }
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
        unsigned bytes = m->b;
        if (file) {
            if (file->archive)
                return 50;
            if (!bytes)
                bytes = file->length;
            if (!bytes)
                return 1006;
            // Section handles still describe a single bounded view.
            if (bytes > ViewStep)
                return 8;
            if (bytes > file->length) {
                if (m->a != 4)
                    return 5;
                if (!resize_contents(file, bytes))
                    return 112;
                file->revision++;
                file->written = file->changed = disk_now;
                watch_modified(file, WatchSize | WatchWrite);
                state_dirty = 1;
            }
        }
        u8 *storage = 0;
        if (!file) {
            if (!section_store)
                return 8;
            bytes = (bytes + ViewPage - 1) & ~(ViewPage - 1u);
            storage = section_store->bytes[section - sections];
            memset(storage, 0, bytes);
        }
        *section = (Section){
            .name = *name, .size = bytes, .protection = m->a, .file = file, .bytes = storage};
        m->error = 0;
    } else if (create)
        m->error = 183;
    section->refs++;
    section->handles++;
    h->section = section;
    h->rights = create ? (m->c ? m->c & 6u : 6) : section_rights(m->a);
    return 0;
}
static void release_view(BrokerView *v) {
    if (v->section) {
        drop_section(v->section);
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
    if (m->op == FlushSection) {
        BrokerView *view = id && id <= ViewCount ? &views[owner][id - 1] : 0;
        if (!view || !view->section || m->a >= view->length || m->b > view->length - m->a)
            m->error = 487;
        else {
            // Stores already reach the broker on instruction retirement.
            // Mark file-backed views for the broker's synchronous state save.
            m->c = !!view->section->file;
            m->value = 1;
        }
        return;
    }
    if (m->op == UnmapSection) {
        if (!id || id > ViewCount || !views[owner][id - 1].section)
            m->error = 487;
        else {
            release_view(&views[owner][id - 1]);
            m->value = 1;
        }
        return;
    }
    unsigned preferred = m->c;
    m->c = 0;
    if (preferred > ViewCount) {
        m->error = 487;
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
        if (access)
            m->c = MapSizeError;
        m->error = 87;
        return;
    }
    if (!(h->rights & (writing ? 2 : 6))) {
        m->error = 5;
        return;
    }
    if (writing && s->protection != 4) {
        m->c = MapProtectionError;
        m->error = 5;
        return;
    }
    for (unsigned i = 0; i < ViewCount; i++) {
        BrokerView *v = &views[owner][i];
        if (!v->section && (!preferred || preferred == i + 1)) {
            s->refs++;
            v->section = s;
            m->a = v->length = m->b ? m->b : s->size;
            m->b = v->rights = writing ? 3 : 1;
            m->value = i + 1;
            return;
        }
    }
    m->error = preferred ? 487 : 8;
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
    MemoryFile *f = v->section->file;
    memcpy(m->data, (f ? f->bytes : v->section->bytes) + m->a, m->n);
    m->a = f ? f->revision : v->section->revision;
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
        MemoryFile *f = v->section->file;
        if (f && (f->image_owners || f->pending || f->length < v->length))
            return 0;
        memcpy((f ? f->bytes : v->section->bytes) + grant.start + m->a, m->data, m->n);
        if (f) {
            f->revision++;
            f->written = f->changed = disk_now;
            watch_modified(f, WatchWrite);
            state_dirty = 1;
        } else
            v->section->revision++;
    }
    grant.owner = 0;
    m->n = 0;
    return 1;
}
