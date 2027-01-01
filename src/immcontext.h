// Each thread owns its default HIMC. An HWND borrows its association,
// while each successful ImmGetContext creates a separate obligation to
// release that (HWND,HIMC) pair, even if the window is later reassigned.
enum { ImeChildren = 1, ImeDefault = 16, ImeIgnoreDetached = 32 };
static ImeState thread_ime[ThreadLimit], custom_ime[ImeLimit];
static u32 ime_disabled, ime_started;
static u32 next_ime_handle = InputContext + 0x100;

static void new_ime(ImeState *ic, unsigned owner, unsigned slot, u32 handle) {
    memset(ic, 0, sizeof *ic);
    ic->owner = owner;
    ic->slot = slot;
    ic->handle = handle;
    ic->mode = ModeHiragana;
}
static ImeState *ime_slot(unsigned owner, unsigned slot) {
    if (slot == ImeDetached || (ime_disabled & (1u << owner)))
        return 0;
    if (slot)
        return &custom_ime[slot - 1];
    ImeState *ic = thread_ime + owner;
    if (!ic->handle)
        new_ime(ic, owner, 0, InputContext + owner);
    return ic;
}
static ImeState *ime_for_window(GuestWindow *w) {
    return w ? ime_slot(w->owner, w->ime_slot) : 0;
}
static ImeState *ime_lookup(u64 handle) {
    if (handle && handle == thread_ime[running].handle)
        return thread_ime + running;
    for (unsigned i = 0; handle && i < ImeLimit; ++i)
        if (custom_ime[i].handle == handle && custom_ime[i].owner == running)
            return custom_ime + i;
    return 0;
}
static u64 ime_create(void) {
    if (ime_disabled & (1u << running))
        return error(50);
    for (unsigned i = 0; i < ImeLimit; ++i) {
        ImeState *ic = custom_ime + i;
        if (ic->handle && (ic->attached || ic->refs || (thread_memory & (1u << ic->owner))))
            continue;
        // Reuse storage but never the identity of a destroyed context.
        if (next_ime_handle > 0x4ffff)
            break;
        // Creating a private context also establishes the default for
        // this thread, even if the thread has never owned an HWND.
        ime_slot(running, 0);
        new_ime(ic, running, i + 1, next_ime_handle++);
        return ic->handle;
    }
    return error(1816);
}
static u64 ime_destroy(u64 handle) {
    ImeState *ic = ime_lookup(handle);
    if (!ic || !ic->slot)
        return error(InvalidHandle);
    if (ic->attached || ic->refs)
        return error(170);
    memset(ic, 0, sizeof *ic);
    return 1;
}
static int ime_suspended(const ImeState *ic) {
    return (ic->raw && held_message(ic->target)) || (ic->key && held_message(ic->key_window));
}
static u64 ime_window(const ImeState *ic) {
    if (!window.hwnd || window.owner != ic->owner || ime_suspended(ic))
        return 0;
    if (ime_for_window(local_window(ic->target)) == ic)
        return ic->target;
    if (ime_for_window(local_window(window.focused)) == ic)
        return window.focused;
    if (ime_for_window(&window) == ic)
        return window.hwnd;
    for (unsigned i = 0; i < child_count; ++i) {
        GuestWindow *w = ordered_child(i);
        if (ime_for_window(w) == ic)
            return w->hwnd;
    }
    return 0;
}
static void ime_unlink(GuestWindow *w, ImeState *ic) {
    if (!ic)
        return;
    if (ic->slot) {
        if (!ic->attached)
            fail("input context attachment count", w->hwnd);
        ic->attached--;
    }
    if (ic->key_window == w->hwnd)
        ic->key_window = ic->key = 0;
    if (ic->result_window == w->hwnd) {
        ic->result_window = 0;
        memset(&ic->result, 0, sizeof ic->result);
    }
    if (ic->target == w->hwnd) {
        ic->target = ic->raw = ic->prefix = ic->variant = ic->delta = ic->visible = 0;
        memset(&ic->composition, 0, sizeof ic->composition);
    }
}
static void release_ime(GuestWindow *w) {
    for (unsigned i = 0; i <= ImeLimit; ++i) {
        if (!w->ime_refs[i])
            continue;
        ImeState *ic = ime_slot(w->owner, i);
        if (w->ime_refs[i] > ic->refs)
            fail("input context reference count", w->hwnd);
        ic->refs -= w->ime_refs[i];
        w->ime_refs[i] = 0;
    }
    ime_unlink(w, ime_for_window(w));
    w->ime_slot = 0;
}
static u64 ime_associate(GuestWindow *w, u64 handle, u32 flags, int extended) {
    if (ime_disabled & (1u << running))
        return error(50);
    if (flags & ~(ImeDefault | ImeChildren | ImeIgnoreDetached))
        return error(87);
    ImeState *next = flags & ImeDefault ? ime_slot(running, 0) : ime_lookup(handle);
    if (handle && !next)
        return error(InvalidHandle);
    ImeState *previous = ime_for_window(w);
    // Resolve only existing descendants. Preflight the entire set before
    // making any change. No guest callback occurs between the two passes.
    GuestWindow *list[ChildLimit + 1];
    unsigned count = 0;
    // The observed IACE_CHILDREN behavior includes hWnd itself.
    list[count++] = w;
    if (flags & ImeChildren) {
        for (unsigned i = 0; i < child_count; ++i) {
            GuestWindow *c = ordered_child(i);
            if (c->owner == running && child_of(w->hwnd, c->hwnd))
                list[count++] = c;
        }
    }
    for (unsigned i = 0; i < count; i++) {
        GuestWindow *c = list[i];
        ImeState *old = ime_for_window(c);
        if (old == next || (!old && (flags & ImeIgnoreDetached)))
            list[i] = 0;
        else if (c->destroying || (old && old->raw && old->target == c->hwnd))
            return error(170);
    }
    for (unsigned i = 0; i < count; i++) {
        GuestWindow *c = list[i];
        if (!c)
            continue;
        ime_unlink(c, ime_for_window(c));
        c->ime_slot = next ? next->slot : ImeDetached;
        if (next && next->slot)
            next->attached++;
    }
    return extended ? 1 : previous ? previous->handle : 0;
}
static u64 ime_binding(unsigned id, const u64 *a) {
    GuestWindow *w = local_window(a[0]);
    if (!w || w->owner != running)
        return error(1400);
    if (id == ApiImmAssociateContext || id == ApiImmAssociateContextEx) {
        int extended = id == ApiImmAssociateContextEx;
        return ime_associate(w, a[1], extended ? (u32)a[2] : 0, extended);
    }
    if (id == ApiImmReleaseContext) {
        ImeState *ic = ime_lookup(a[1]);
        if (!ic || !ic->refs || !w->ime_refs[ic->slot])
            return error(InvalidHandle);
        w->ime_refs[ic->slot]--;
        ic->refs--;
        return 1;
    }
    ImeState *ic = ime_for_window(w);
    if (id == ApiImmGetVirtualKey)
        return ic && ic->key && ic->key_window == w->hwnd ? ic->key : VirtualProcessKey;
    if (!ic)
        return 0;
    if (ic->refs == 256)
        return error(1816);
    if (!ic->raw && !ic->key)
        ic->target = w->hwnd;
    w->ime_refs[ic->slot]++;
    ic->refs++;
    return ic->handle;
}

// Only threads belonging to this process have a local context table.
// Both calls accept -1 for this process. Unknown IDs must not change
// the caller's last error for enumeration. Disable has its own error.
static u32 ime_thread_mask(u32 tid) {
    if (tid == ~0u)
        return (1u << ThreadLimit) - 1;
    if (!tid)
        return 1u << running;
    for (unsigned i = 0; i < thread_count; ++i)
        if ((thread_memory & (1u << i)) && thread_id(i) == tid)
            return 1u << i;
    return 0;
}
static u64 ime_disable(u32 tid) {
    u32 mask = ime_thread_mask(tid);
    if (!mask)
        return error(87);
    u32 selected = mask & thread_memory & ~ime_disabled;
    if (ime_started & selected)
        return error(170);
    for (unsigned i = 0; i < ThreadLimit; ++i) {
        const ImeState *ic = thread_ime + i;
        if ((selected & (1u << i)) && (ic->refs || ic->enumerating || ic->raw || ic->key))
            return error(170);
    }
    for (unsigned i = 0; i < ImeLimit; ++i)
        if (custom_ime[i].handle && (selected & (1u << custom_ime[i].owner)))
            return error(170);
    // Include not-yet-created thread slots for the process-wide request.
    for (unsigned i = 0; i < ThreadLimit; ++i)
        if (selected & (1u << i))
            memset(thread_ime + i, 0, sizeof *thread_ime);
    ime_disabled |= mask;
    return 1;
}
static u64 ime_enumerate(u32 tid, u64 proc, u64 param) {
    u32 mask = ime_thread_mask(tid);
    if (!mask || !window_callback(proc))
        return 0;
    mask &= thread_memory & ~ime_disabled;
    // A first enumeration can see the caller's default HIMC before
    // either CreateWindow or ImmCreateContext. Never start another thread.
    if (mask & (1u << running))
        ime_slot(running, 0);
    // The fixed arrays never move. Pair each slot with its original
    // identity so a callback cannot substitute a newly allocated HIMC.
    enum { Slots = ThreadLimit + ImeLimit };
    struct {
        ImeState *ic;
        u32 handle;
    } list[Slots];
    unsigned count = 0;
    for (unsigned i = 0; i < Slots; ++i) {
        ImeState *ic = i < ThreadLimit ? thread_ime + i : custom_ime + (i - ThreadLimit);
        if (!ic->handle || !(mask & (1u << ic->owner)))
            continue;
        // Newer threads precede older ones. Within each thread return
        // the default first, then custom contexts in reverse creation
        // order, even after storage for a destroyed handle is reused.
        unsigned k = count++;
        while (k) {
            const ImeState *prior = list[k - 1].ic;
            if (prior->owner > ic->owner ||
                (prior->owner == ic->owner && (!prior->slot || prior->handle > ic->handle)))
                break;
            list[k] = list[k - 1];
            k--;
        }
        list[k].ic = ic;
        list[k].handle = ic->handle;
    }
    for (unsigned i = 0; i < count; ++i) {
        ImeState *ic = list[i].ic;
        if (ic->handle != list[i].handle || !(thread_memory & (1u << ic->owner)))
            continue;
        // Allow queries of the default context during this callback
        // without inventing an ImmGetContext reference on a window.
        int shared = !ic->slot;
        if (shared)
            ic->enumerating++;
        u32 more = call_guest4(proc, ic->handle, param, 0, 0);
        if (shared)
            ic->enumerating--;
        if (!more)
            return 0;
    }
    return 1;
}
