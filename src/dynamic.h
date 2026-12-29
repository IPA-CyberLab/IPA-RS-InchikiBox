// Inputs are read-only host snapshots admitted before isolation. A guest
// request can make a validated image visible, never resolve a Linux path.
static u64 (*invoke_library)(u64, u64, u64, u64, u64);

static int library_notice(unsigned index, unsigned reason) {
    LibraryEvents *e = library_events + index;
    if (in_callback)
        fail("recursive loader notification", index);
    in_callback = 1;
    int accepted = 1;
    for (unsigned i = e->first; i < e->end; i++) {
        LoaderCall call = callbacks[i];
        if (reserved_action_library && reason == 1 && call.dll_main) {
            memset(&attach_issue, 0, sizeof(attach_issue));
            attach_issue.active = 1;
        }
        u32 result = invoke_library(call.target, call.base, reason, 0, 0);
        attach_issue.active = 0;
        if (reason == 1 && call.dll_main && !result)
            accepted = 0;
    }
    in_callback = 0;
    return accepted;
}
static void activate_tls(unsigned index, int active) {
    LibraryEvents *e = library_events + index;
    if (!e->length)
        return;
    unsigned bit = 1u << e->slot;
    if (active)
        inactive_tls &= ~bit;
    else
        inactive_tls |= bit;
    for (unsigned i = 0; i < thread_count; i++)
        if (thread_memory & (1u << i))
            reset_slot(TEB_AT(i), e->slot, active);
}
static void sync_imports(void) {
    unsigned required = active_imports();
    for (unsigned i = 1; i < SystemLimit; i++) {
        if (required & (1u << i)) {
            if (!systems[i].va) {
                link_system(i, 0);
                enable_exports(i, 1);
                add_loaded(i);
            }
        } else if (systems[i].va && !permanent[i] && !references[i]) {
            systems[i].va = 0;
            enable_exports(i, 0);
            remove_loaded(i);
        }
    }
}
// Traverse in reverse initialization order. Dependencies of a retained
// module have not yet been visited, even with diamonds in the import graph.
static void release_unused(unsigned initialized) {
    unsigned keep = 0;
    for (unsigned i = attached; i; i--) {
        unsigned index = attach_order[i - 1];
        ExportTable *t = tables + index;
        if (!t->deferred_base || t->fixed || t->pins)
            keep |= 1u << index;
        if (keep & (1u << index)) {
            Module *m = libraries + index;
            for (unsigned j = 0; j < m->dependency_count; j++)
                keep |= 1u << m->dependencies[j];
        } else if (i <= initialized)
            library_notice(index, 0);
    }
    unsigned now = 0;
    for (unsigned i = 0; i < attached; i++) {
        unsigned index = attach_order[i];
        if (keep & (1u << index))
            attach_order[now++] = index;
        else {
            activate_tls(index, 0);
            tables[index].color = 0;
            if (exclusive_bytes && module_at(reservation) == &libraries[index])
                exclusive_bytes = 0;
            // Reload restores the original page attributes as well as data.
            if (libraries[index].read_only) {
                memset(libraries[index].read_only, 0, sizeof locked_pages[0]);
                libraries[index].read_only = 0;
            }
            libraries[index].va = 0;
            remove_loaded(SystemLimit + index);
        }
    }
    attached = now;
    now = 0;
    for (unsigned i = 0; i < discovered; i++)
        if (keep & (1u << load_order[i]))
            load_order[now++] = load_order[i];
    discovered = now;
    if (attached != discovered)
        fail("inconsistent dynamic module order", attached);
    sync_imports();
    refresh_notifications();
}
static int activate_library(unsigned index) {
    Module root = {.dependencies = {index}, .dependency_count = 1};
    unsigned previous = attached;
    visit_dependencies(&root);
    for (unsigned i = previous; i < discovered; i++) {
        unsigned n = load_order[i];
        if (!tables[n].deferred_base || libraries[n].va)
            fail("unexpected deferred module state", n);
        libraries[n].va = tables[n].deferred_base;
        copy_writable(n, 1);
        activate_cookie(libraries + n);
        activate_tls(n, 1);
        add_loaded(SystemLimit + n);
    }
    sync_imports();
    refresh_notifications();
    for (unsigned i = previous; i < attached; i++) {
        if (!library_notice(attach_order[i], 1)) {
            // The failing DllMain receives detach too. Do not notify
            // modules whose process initialization has not yet begun.
            release_unused(i + 1);
            return error(1114);
        }
    }
    return 1;
}
