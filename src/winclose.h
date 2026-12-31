// Event subscriptions hold guest delegates, never host code addresses.
// Tokens are local to the worker. They do not expose an object slot or
// reuse a cancelled subscription's identity.
typedef struct {
    u64 token, delegate;
    unsigned sender, thread;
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
static u32 rt_subscribe(RtObject *ref, u64 handler, u64 out) {
    if (!out)
        return ComPointer;
    save(out, 8, 0);
    if (!handler)
        return ComPointer;
    if (!ref->buffer.data || ref->buffer.closing || ref->buffer.parent == ComObjectCount ||
        rt_objects[ref->buffer.parent].buffer.closing)
        return RtClosed;
    rt_hold(ref);
    rt_delegate(handler, 1, 0);
    u32 status = ComNoMemory;
    if (!ref->buffer.data || ref->buffer.parent == ComObjectCount)
        status = RtClosed;
    else if (rt_last_token < (~0ul >> 1)) {
        for (unsigned i = 0; i < ComObjectCount; ++i) {
            RtListener *l = rt_listeners + i;
            if (l->token)
                continue;
            *l = (RtListener){++rt_last_token, handler, ref->faces[0], running};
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
static u32 rt_unsubscribe(RtObject *ref, u64 token) {
    for (unsigned i = 0; i < ComObjectCount; ++i) {
        RtListener *l = rt_listeners + i;
        if (!token || l->token != token || l->sender != ref->faces[0])
            continue;
        if (l->thread != running)
            return ComSameThread;
        u64 handler = l->delegate;
        *l = (RtListener){0};
        rt_hold(ref);
        rt_delegate(handler, 2, 0);
        rt_unhold(ref);
        break;
    }
    return 0;
}
// Check all affected subscriptions before changing state. This worker only
// dispatches on the registering thread and cannot marshal across apartments.
static u32 rt_close_thread(const RtObject *b) {
    for (unsigned i = 0; i < ComObjectCount; ++i) {
        const RtListener *l = rt_listeners + i;
        if (l->token && l->thread != running &&
            (l->sender == b->faces[0] ||
             (b->type == RtMemory && rt_objects[l->sender].buffer.parent == b->faces[0])))
            return ComSameThread;
    }
    return 0;
}
static void rt_drain(RtObject *b) {
    // Do not keep a pointer into the table across a guest call. A callback
    // can revoke a later registration or create a new unrelated buffer.
    int notify = b->type == RtMemory;
    // Release may reenter Close on the parent. Detach first, so that a
    // reference being destroyed cannot become the sender of another event.
    if (!notify)
        b->buffer.parent = ComObjectCount;
    for (;;) {
        RtListener *first = 0;
        for (unsigned i = 0; i < ComObjectCount; ++i) {
            RtListener *l = rt_listeners + i;
            if (!l->token || (first && first->token < l->token))
                continue;
            const RtObject *candidate = rt_objects + l->sender;
            if (notify ? candidate->refs && candidate->buffer.parent == b->faces[0]
                       : l->sender == b->faces[0])
                first = l;
        }
        if (!first)
            break;
        RtObject *sender = rt_objects + first->sender;
        u64 handler = first->delegate;
        *first = (RtListener){0};
        if (notify) {
            rt_hold(sender);
            rt_delegate(handler, 3, rt_address(sender, 0));
        }
        rt_delegate(handler, 2, 0);
        if (notify)
            rt_unhold(sender);
    }
    if (notify) {
        for (unsigned i = 0; i < ComObjectCount; ++i) {
            RtObject *view = rt_objects + i;
            if (view->type == RtMemRef && view->buffer.parent == b->faces[0])
                view->buffer.parent = ComObjectCount;
        }
    }
}
