// An entry is indexed by (export ordinal - base). Empty ordinal slots have
// no target. Symbols belong to a specific DLL, never a flat global namespace.
// Divide the original storage across the actual DLLs. Keep the same
// aggregate ceiling, including unused ordinals and deferred libraries.
enum { ExportLimit = 64 * LibraryLimit };
typedef struct {
    char name[128], forward[128];
    u64 address;
    unsigned visiting;
} Export;
typedef struct {
    char name[128];
    unsigned first, count, pins, color;
    unsigned fixed;
    u64 deferred_base;
    u16 pristine[ImageLimit / Page];
    Export *slots;
} ExportTable;
static ExportTable *tables;
static Export *export_storage;
static int dynamic_set;
static unsigned attach_order[LibraryLimit], load_order[LibraryLimit], attached, discovered;
static int same_ascii(const char *x, const char *y) {
    while (*x && *x == *y) {
        x++;
        y++;
    }
    return *x == *y;
}
static int dll_matches(const char *name, const char *candidate, int bare) {
    while (*name && *candidate && (unsigned)*name == fold_path((u8)*candidate)) {
        name++;
        candidate++;
    }
    return !*candidate && (!*name || (bare && same_ascii(name, ".dll")));
}
static unsigned find_dll(const char *name, int bare) {
    for (unsigned i = 0; i < library_count; i++)
        if (dll_matches(tables[i].name, name, bare))
            return i;
    return LibraryLimit;
}
static void add_dependency(Module *source, unsigned target) {
    for (unsigned i = 0; i < source->dependency_count; i++)
        if (source->dependencies[i] == target)
            return;
    if (target >= library_count || source->dependency_count == LibraryLimit)
        fail("invalid DLL dependency", target);
    source->dependencies[source->dependency_count++] = target;
}
static Export *ordinal_export(ExportTable *t, u64 number) {
    if (number < t->first || number - t->first >= t->count)
        return 0;
    return &t->slots[number - t->first];
}
static Export *named_export(ExportTable *t, const char *name) {
    for (unsigned i = 0; i < t->count; i++)
        if (t->slots[i].name[0] && same_ascii(t->slots[i].name, name))
            return &t->slots[i];
    return 0;
}
static void read_exports(unsigned index) {
    ExportTable *t = &tables[index];
    u64 d = current->dir[0], end = d + current->size[0];
    if (current->size[0] < 40)
        fail("missing export directory", d);
    u64 name = rva(d + 12, 4);
    symbol(t->name, name, 1);
    if (owner_of(name))
        fail("system DLL shadowing", name);
    for (unsigned i = 0; i < index; i++)
        if (same_ascii(t->name, tables[i].name))
            fail("duplicate DLL name", name);
    for (unsigned i = 0; t->name[i]; i++)
        if (t->name[i] == '/' || t->name[i] == '\\' || t->name[i] == ':')
            fail("DLL path in export identity", name);
    t->first = rva(d + 16, 4);
    t->count = rva(d + 20, 4);
    unsigned named = rva(d + 24, 4);
    u64 table = rva(d + 28, 4), names = rva(d + 32, 4), ordinals = rva(d + 36, 4);
    if (!t->first || !t->count || t->count > ExportLimit || t->first > 65536u - t->count ||
        named > t->count || !table || (named && (!names || !ordinals)))
        fail("invalid export table", d);
    unsigned occupied = 0;
    for (unsigned i = 0; i < index; i++)
        occupied += tables[i].count;
    if (t->count > ExportLimit - occupied)
        fail("combined export quota", occupied + t->count);
    t->slots = export_storage + occupied;
    for (unsigned i = 0; i < t->count; i++) {
        u64 offset = rva(table + 4 * i, 4);
        if (!offset)
            continue;
        Export *e = &t->slots[i];
        if (offset >= d && offset < end) {
            if (offset + symbol(e->forward, offset, 0) >= end)
                fail("forwarder outside export directory", offset);
        } else {
            if (offset >= module_room(current) || (arm && (offset & 3)))
                fail("invalid export RVA", offset);
            e->address = current->va + offset;
            access_at(e->address, arm ? 4 : 1, X);
        }
    }
    for (unsigned i = 0; i < named; i++) {
        unsigned slot = rva(ordinals + 2 * i, 2);
        if (slot >= t->count)
            fail("invalid export ordinal", slot);
        Export *e = &t->slots[slot];
        if (e->name[0] || (!e->address && !e->forward[0]))
            fail("duplicate or absent export ordinal", slot);
        char label[128];
        unsigned length = symbol(label, rva(names + 4 * i, 4), 0);
        if (named_export(t, label))
            fail("duplicate export name", i);
        memcpy(e->name, label, length + 1);
    }
}
// Forwarding is limited to the approved images in the same worker. Even
// indirect references must resolve before any guest loader callback runs.
static unsigned forward_host(const char *name, unsigned n) {
    if (n >= 4 && contract_prefix(name[0], name[1], name[2], name[3])) {
        int found = contract_owner(name);
        if (found < 0)
            fail("unsupported forwarded API set", n);
        return found;
    }
    for (unsigned i = 1; i < SystemLimit; ++i)
        if (dll_matches(module_names[i], name, 1))
            return i;
    return Custom;
}
static u64 follow_export(unsigned index, Export *e) {
    if (e->address)
        return e->address;
    if (!e->forward[0])
        return 0;
    if (e->visiting)
        fail("forwarded export cycle", index);
    e->visiting = 1;
    char module[128];
    unsigned n = 0;
    while (e->forward[n] && e->forward[n] != '.') {
        module[n] = e->forward[n];
        n++;
    }
    if (!n || !e->forward[n] || !e->forward[n + 1])
        fail("malformed forwarded export", index);
    module[n] = 0;
    const char *name = e->forward + n + 1;
    unsigned host = forward_host(module, n);
    if (host) {
        if (host == NtKernel || driver_worker || (*name == '#' && !sparse_exports(host)))
            fail("unsupported system forwarder", index);
        unsigned number =
            *name == '#' ? numbered_service(host, parse_export_number(name)) : ApiCount;
        for (unsigned i = 0; i < ApiCount; ++i) {
            if (!module_exports(host, i) ||
                (*name == '#' ? i != number : !same_ascii(name, services[i].name)))
                continue;
            link_system(host, !dynamic_set);
            libraries[index].system_mask |= 1u << host;
            e->visiting = 0;
            return e->address = bind_service(host, i);
        }
        say("unsupported forwarded import ");
        say(name);
        say(" ");
        fail("DLL index", index);
    }
    unsigned target = find_dll(module, 1);
    if (target == LibraryLimit)
        fail("unsupported forwarded DLL", index);
    if (index != target)
        add_dependency(&libraries[index], target);
    Export *destination;
    if (*name == '#') {
        unsigned ordinal = 0;
        while (*++name) {
            if (*name < '0' || *name > '9')
                fail("invalid forwarded ordinal", index);
            ordinal = ordinal * 10 + *name - '0';
            if (ordinal > 65535)
                fail("invalid forwarded ordinal", ordinal);
        }
        destination = ordinal_export(tables + target, ordinal);
    } else
        destination = named_export(tables + target, name);
    if (!destination || !(e->address = follow_export(target, destination)))
        fail("unresolved forwarded export", index);
    e->visiting = 0;
    return e->address;
}
static void visit_dependencies(Module *m) {
    for (unsigned i = 0; i < m->dependency_count; i++) {
        unsigned index = m->dependencies[i];
        ExportTable *t = tables + index;
        if (t->color == 2)
            continue;
        if (t->color == 1)
            fail("cyclic DLL imports", index);
        t->color = 1;
        load_order[discovered++] = index;
        visit_dependencies(libraries + index);
        t->color = 2;
        attach_order[attached++] = index;
    }
}
// Load-time imports stay in the graph for the entire process. Check every
// extra DLL before handing control to the guest, including the dependencies
// of a LoadLibrary call which may never take place. Leave only the original
// executable's closure in the two active traversal orders.
static void check_library_set(void) {
    visit_dependencies(&exe);
    if (attached == library_count)
        return;
    if (!dynamic_set)
        fail("supplied DLL is not a dependency", library_count - attached);
    unsigned initial = attached;
    for (unsigned i = 0; i < library_count; i++) {
        if (tables[i].color)
            continue;
        Module root = {.dependencies = {i}, .dependency_count = 1};
        visit_dependencies(&root);
    }
    for (unsigned i = initial; i < attached; i++) {
        unsigned index = attach_order[i];
        tables[index].deferred_base = libraries[index].va;
        tables[index].color = 0;
    }
    attached = discovered = initial;
}
static unsigned active_imports(void) {
    unsigned mask = exe.system_mask;
    for (unsigned i = 0; i < attached; i++)
        mask |= libraries[attach_order[i]].system_mask;
    return mask;
}
