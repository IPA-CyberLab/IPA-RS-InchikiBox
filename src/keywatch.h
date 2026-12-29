// Registration lifetime follows an open key and optionally the issuing
// thread. The receiver can close its event handle without allowing a later
// handle to capture a completion. No guest pointers enter this table.
#define KEY_WAIT_BASE 0xfffffffff4000000ul
enum {
    KeyObservers = 32,
    KeyIndependent = 0x10000000,
    KeySubtree = 16,
    KeyRegistered = 32,
    KeyQueued = 64
};
typedef struct {
    KeyHandle *handle;
    SyncObject *event;
    unsigned thread;
    int independent;
} KeyObserver;
static KeyObserver observers[Clients][KeyObservers];
static KeyHandle current_user_notify[Clients];
static unsigned registrations;
static u32 observing[Clients], key_waiting[Clients], key_ready[Clients];
static void key_complete(unsigned owner, unsigned index) {
    KeyObserver *request = &observers[owner][index];
    if (request->event) {
        signal_wait_target(request->event);
        request->event->refs--;
    } else
        key_ready[owner] |= 1u << request->thread;
    *request = (KeyObserver){0};
    observing[owner] &= ~(1u << index);
}
static void key_closed(KeyHandle *h) {
    if (!(h->filter & KeyRegistered))
        return;
    h->filter = 0;
    registrations--;
    for (unsigned p = 0; p < Clients; p++)
        for (u32 mask = observing[p]; mask; mask &= mask - 1) {
            unsigned i = __builtin_ctz(mask);
            if (observers[p][i].handle == h)
                key_complete(p, i);
        }
}
static void key_retire(unsigned owner, unsigned thread) {
    for (u32 mask = observing[owner]; mask; mask &= mask - 1) {
        unsigned i = __builtin_ctz(mask);
        KeyObserver *r = &observers[owner][i];
        if (r->thread == thread && (!r->independent || !r->event))
            key_complete(owner, i);
    }
    key_ready[owner] &= ~(1u << thread);
    key_waiting[owner] &= ~(1u << thread);
}
static void key_departure(unsigned owner) {
    key_closed(&current_user_notify[owner]);
    current_user_notify[owner] = (KeyHandle){0};
    key_ready[owner] = key_waiting[owner] = 0;
}
// The key records its first filter for the lifetime of the open. A
// change in the gap after notification and before the next registration
// is coalesced; it will satisfy one request immediately.
static void key_change_for(unsigned owner, KeyHandle *h, const RegistryKey *k, u32 reason) {
    if (!(h->filter & KeyRegistered))
        return;
    const RegistryKey *root = &registry->keys[h->key];
    if (!reason) {
        if (root != k)
            return;
    } else if (!(h->filter & reason) || (root != k && (!(h->filter & KeySubtree) ||
                                                       (h->key && !subkey(&k->path, &root->path)))))
        return;
    int delivered = 0;
    for (u32 mask = observing[owner]; mask; mask &= mask - 1) {
        unsigned i = __builtin_ctz(mask);
        if (observers[owner][i].handle == h) {
            key_complete(owner, i);
            delivered = 1;
        }
    }
    if (!delivered)
        h->filter |= KeyQueued;
}
static void key_changed(const RegistryKey *k, u32 reason) {
    if (!registrations)
        return;
    for (unsigned p = 0; p < Clients; p++) {
        key_change_for(p, &current_user_notify[p], k, reason);
        for (unsigned j = 0; j < registry->count[p]; j++)
            key_change_for(p, &registry->opened[p][j], k, reason);
    }
}
static u32 key_subscribe(unsigned owner, KeyHandle *h, const Message *m) {
    const u32 mask = 15 | KeyIndependent;
    if ((m->a & ~mask) || m->b & ~3u || m->c >= ThreadLimit || (terminated[owner] & (1u << m->c)))
        return 87;
    if (!h) {
        h = &current_user_notify[owner];
        h->access = KeyAll;
    }
    if (!(h->access & KeyNotify))
        return 5;
    SyncObject *event = 0;
    if (m->b & 2) {
        if (!m->completion_event)
            return 87;
        Handle *e = lookup(owner, m->completion_event);
        if (!e || !e->sync || e->sync->kind != OpenEvent)
            return 6;
        if (!(e->rights & CanChange))
            return 5;
        event = e->sync;
    } else if (m->completion_event || (key_waiting[owner] & (1u << m->c)))
        return 87;
    u32 empty = ~observing[owner];
    if (!empty)
        return 8;
    unsigned slot = __builtin_ctz(empty);
    if (!(h->filter & KeyRegistered)) {
        h->filter = KeyRegistered | (m->a & 15) | (m->b & 1 ? KeySubtree : 0);
        registrations++;
    }
    if (event) {
        event->refs++;
        event->signaled = 0;
    } else
        key_waiting[owner] |= 1u << m->c;
    observers[owner][slot] = (KeyObserver){h, event, m->c, !!(m->a & KeyIndependent)};
    observing[owner] |= 1u << slot;
    if (h->filter & KeyQueued) {
        h->filter &= ~KeyQueued;
        key_complete(owner, slot);
    }
    return 0;
}
// A separate slot avoids manufacturing an event handle in the guest.
static int key_resume(unsigned owner, unsigned thread) {
    u32 bit = 1u << thread;
    if (!(key_waiting[owner] & bit))
        return -1;
    if (!(key_ready[owner] & bit))
        return 0;
    key_ready[owner] &= ~bit;
    key_waiting[owner] &= ~bit;
    return 1;
}
