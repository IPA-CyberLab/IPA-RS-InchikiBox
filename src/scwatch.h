// One outstanding subscription per service. Only the controller registers
// watches. The broker stores a tagged handle, never the callback or buffer.
// Once a transition matches, preserve its status even if another one arrives
// before the controller enters its next alertable wait.
typedef struct {
    u64 handle, sequence;
    unsigned requested, delivered, triggered;
    u32 snapshot[9];
} ScSubscription;
static ScSubscription sc_subscriptions[ScWatchLimit];
static unsigned sc_tracked, sc_ready;
static u64 sc_sequence;

static void sc_untrack(unsigned slot) {
    sc_tracked &= ~(1u << slot);
    sc_ready &= ~(1u << slot);
    sc_subscriptions[slot] = (ScSubscription){0};
}
static void sc_forget(u64 handle) {
    for (unsigned mask = sc_tracked; mask; mask &= mask - 1) {
        unsigned slot = __builtin_ctz(mask);
        if (sc_subscriptions[slot].handle == handle)
            sc_untrack(slot);
    }
}
// Only publication and final removal change the service catalog. A
// failed install, a request to delete, or a status change cannot publish
// a name. Query the caller's rights once per matching catalog event.
static Name sc_catalog_notice;
static void sc_catalog_event(unsigned slot, unsigned change) {
    ScSubscription *w = &sc_subscriptions[ScCatalogSlot];
    if (!(w->requested & change) || w->triggered)
        return;
    ScEntry entry;
    if (!sc_handle(0, w->handle) || !sc_entry(slot, &entry) ||
        (entry.policy && !sc_permits(entry.policy, 0, ScQueryStatus)))
        return;
    sc_catalog_notice = *entry.name;
    w->triggered = change;
    w->sequence = ++sc_sequence;
    sc_ready |= 1u << ScCatalogSlot;
}
static void sc_capture(void) {
    for (unsigned mask = sc_tracked; mask; mask &= mask - 1) {
        unsigned slot = __builtin_ctz(mask);
        ScSubscription *w = &sc_subscriptions[slot];
        if (slot == ScCatalogSlot)
            continue;
        ScEntry entry;
        if (!sc_handle(0, w->handle) || !sc_entry(slot, &entry)) {
            sc_untrack(slot);
            continue;
        }
        u32 state = entry.status[1];
        if (state < ServiceStopped || state > ServicePaused)
            continue;
        u32 bit = 1u << (state - 1);
        if (w->delivered != bit)
            w->delivered = 0;
        if (!w->requested || w->triggered)
            continue;
        if (entry.deleted) {
            // The notification carries an error, not a usable status.
            w->triggered = ScDeletePending;
        } else {
            if (!(w->requested & bit) || w->delivered == bit)
                continue;
            memcpy(w->snapshot, entry.status, 7 * sizeof(u32));
            w->snapshot[7] = sc_has_process(state) ? entry.process : 0;
            w->snapshot[8] = 0;
            w->triggered = w->delivered = bit;
        }
        w->sequence = ++sc_sequence;
        sc_ready |= 1u << slot;
    }
}
static unsigned sc_subscribe(const ScHandle *h, Message *m, unsigned n) {
    if (h->owner)
        return 5;
    if (n || m->view || m->b || m->c)
        return 87;
    if (device_mode)
        return 50;
    int catalog = h->kind == 1;
    if (!(h->access & (catalog ? ScEnumerateAccess : ScQueryStatus)))
        return 5;
    unsigned slot = catalog ? ScCatalogSlot : sc_entry_slot(h);
    ScEntry entry = {0};
    if (!catalog && (slot >= ScCatalogSlot || !sc_entry(slot, &entry)))
        return 6;
    ScSubscription *w = &sc_subscriptions[slot];
    if (m->op == ScUnwatch) {
        if (m->a || !w->requested || w->handle != m->value)
            return 87;
        sc_untrack(slot);
        m->value = 1;
        return 0;
    }
    if (entry.deleted)
        return 1072;
    unsigned allowed = catalog ? (ScCreated | ScDeleted) : (ScStateMask | ScDeletePending);
    if (!m->a || (m->a & ~allowed))
        return 87;
    if (w->requested)
        return 1242; // ERROR_ALREADY_REGISTERED
    w->handle = m->value;
    w->requested = m->a;
    sc_tracked |= 1u << slot;
    sc_capture();
    m->a = !!sc_ready;
    m->value = 1;
    return 0;
}
static unsigned sc_receive(unsigned owner, Message *m, unsigned n) {
    if (owner)
        return 5;
    if (n || m->value || m->a || m->b || m->c || m->view)
        return 87;
    sc_capture();
    if (!sc_ready) {
        m->value = 1;
        return 0;
    }
    unsigned slot = __builtin_ctz(sc_ready);
    for (unsigned mask = sc_ready; mask; mask &= mask - 1) {
        unsigned j = __builtin_ctz(mask);
        if (sc_subscriptions[j].sequence < sc_subscriptions[slot].sequence)
            slot = j;
    }
    ScSubscription *w = &sc_subscriptions[slot];
    m->value = w->handle;
    m->a = w->triggered;
    if (slot == ScCatalogSlot) {
        m->n = 2 * units(&sc_catalog_notice);
        memcpy(m->data, sc_catalog_notice.ch, m->n);
        sc_untrack(slot);
    } else if (w->triggered == ScDeletePending)
        m->b = 1072;
    else {
        m->n = 36;
        for (unsigned i = 0; i < 9; i++)
            encode(m->data + i * 4, 4, w->snapshot[i]);
    }
    sc_ready &= ~(1u << slot);
    w->requested = w->triggered = 0;
    m->c = !!sc_ready;
    return 0;
}
