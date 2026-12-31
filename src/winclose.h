// Event subscriptions hold guest delegates, never host code addresses.
// Tokens are local to the worker. They do not expose an object slot or
// reuse a cancelled subscription's identity.
typedef struct {
    u64 token, delegate;
    unsigned sender, thread;
    int invoking, revoked;
} RtListener;
static RtListener rt_listeners[ComObjectCount];
static u64 rt_last_token;
static u32 rt_delegate(u64 handler, unsigned slot, u64 sender) {
    u64 vtable = load(handler, 8);
    if (!vtable || vtable > ~0ul - 32)
        fail("WinRT delegate table", vtable);
    u64 target = load(vtable + slot * 8, 8);
    if (!target)
        fail("WinRT delegate method", slot);
    return call_guest4(target, handler, sender, 0, 0);
}
// The delegate may close an object or release its last external reference
// during AddRef, Release or Invoke. Keep the identity until we return.
static void rt_hold(RtObject *object) {
    if (!object->refs || object->refs == ~0u)
        fail("WinRT callback reference count", object->faces[0]);
    object->refs++;
    object->holds++;
}
static void rt_unhold(RtObject *object) {
    object->holds--;
    rt_release(object);
}
// Without cross-apartment marshaling, each event has one dispatch thread.
static u32 rt_close_thread(const RtObject *ref) {
    if (ref->type != RtMemRef)
        return 0;
    for (unsigned i = 0; i < ComObjectCount; ++i) {
        const RtListener *l = rt_listeners + i;
        if (l->token && l->sender == ref->faces[0] && l->thread != running)
            return ComSameThread;
    }
    return 0;
}
static u32 rt_subscribe(RtObject *ref, u64 handler, u64 out) {
    if (!out)
        return ComPointer;
    save(out, 8, 0);
    if (!handler)
        return ComPointer;
    if (!ref->buffer.data)
        return RtClosed;
    if (rt_close_thread(ref))
        return ComSameThread;
    rt_hold(ref);
    rt_delegate(handler, 1, 0);
    u32 status = ComNoMemory;
    if (!ref->buffer.data)
        status = RtClosed;
    else if (rt_last_token < (~0ul >> 1)) {
        for (unsigned i = 0; i < ComObjectCount; ++i) {
            RtListener *l = rt_listeners + i;
            if (l->token)
                continue;
            *l = (RtListener){.token = ++rt_last_token,
                              .delegate = handler,
                              .sender = ref->faces[0],
                              .thread = running};
            save(out, 8, l->token);
            status = 0;
            break;
        }
    }
    if (status)
        rt_delegate(handler, 2, 0);
    rt_unhold(ref);
    return status;
}
static void rt_detach(RtListener *l) {
    if (l->invoking) {
        l->revoked = 1;
        return;
    }
    u64 handler = l->delegate;
    *l = (RtListener){0};
    rt_delegate(handler, 2, 0);
}
static u32 rt_unsubscribe(RtObject *ref, u64 token) {
    for (unsigned i = 0; i < ComObjectCount; ++i) {
        RtListener *l = rt_listeners + i;
        if (!token || l->token != token || l->sender != ref->faces[0])
            continue;
        if (l->thread != running)
            return ComSameThread;
        rt_hold(ref);
        rt_detach(l);
        rt_unhold(ref);
        break;
    }
    return 0;
}
// The observed event belongs to the individual reference. Its capacity is
// zero while Invoke runs. Delegates remain subscribed until removal or final
// Release. A revoked in-flight delegate must live through its own callback.
static void rt_notify_closed(RtObject *ref) {
    u64 last = 0;
    for (;;) {
        RtListener *next = 0;
        for (unsigned i = 0; i < ComObjectCount; ++i) {
            RtListener *l = rt_listeners + i;
            if (l->token > last && l->sender == ref->faces[0] && (!next || l->token < next->token))
                next = l;
        }
        if (!next)
            return;
        last = next->token;
        next->invoking = 1;
        rt_delegate(next->delegate, 3, rt_address(ref, 0));
        next->invoking = 0;
        if (next->revoked)
            rt_detach(next);
    }
}
static void rt_forget_listeners(const RtObject *ref) {
    for (unsigned i = 0; i < ComObjectCount; ++i) {
        RtListener *l = rt_listeners + i;
        if (l->token && l->sender == ref->faces[0])
            rt_detach(l);
    }
}
