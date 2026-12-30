// Process-private CLSCTX_INPROC_SERVER registrations. A raw interface
// pointer is never dispatched across apartments or passed to another worker.
enum {
    ComNotInitialized = 0x800401f0u,
    ComUnregistered = 0x80040154u,
    ComNoInterface = 0x80004002u,
    ComNotImplemented = 0x80004001u,
    ComFailed = 0x80004005u,
    ComNoAggregation = 0x80040110u,
    ComSameThread = 0x8001010eu,
    ComRegistrations = 16
};
typedef struct {
    u64 first, last, object;
    u32 cookie, owner;
} ComFactory;
static ComFactory factories[ComRegistrations];
static u32 factory_cookie;
static unsigned factory_busy;
static u32 com_addref(u64 p) {
    return call_guest4(interface_method(p, 1), p, 0, 0, 0);
}
static u32 com_release(u64 p) {
    return call_guest4(interface_method(p, 2), p, 0, 0, 0);
}
static u32 com_register(const u64 *a) {
    if (!a[0] || !a[1] || !a[4])
        return ComArgument;
    // REGCLS_MULTIPLEUSE in this process only. No LocalServer, remote,
    // surrogate, marshaling or registry-based DLL activation.
    if ((u32)a[2] != 1 || (u32)a[3] != 1)
        return ComNotImplemented;
    if (factory_busy)
        return ComFailed;
    if (!threads[running].com_depth)
        return ComNotImplemented;
    u64 first = load(a[0], 8), last = load(a[0] + 8, 8);
    access_at(a[4], 4, W);
    ComFactory *slot = 0;
    for (unsigned i = 0; i < ComRegistrations; i++) {
        ComFactory *f = factories + i;
        if (f->cookie && threads[f->owner].state == Terminated)
            *f = (ComFactory){0};
        if (f->cookie && f->first == first && f->last == last)
            return 0x800401fcu; // CO_E_OBJISREG
        if (!f->cookie && !slot)
            slot = factories + i;
    }
    if (!slot || factory_cookie == ~0u)
        return ComNoMemory;
    factory_busy++;
    com_addref(a[1]);
    *slot = (ComFactory){first, last, a[1], ++factory_cookie, running};
    factory_busy--;
    save(a[4], 4, slot->cookie);
    return 0;
}
static void com_unregister(ComFactory *f) {
    u64 object = f->object;
    // An object's Release may itself request activation. It must see
    // the revoked state and may not revoke the same cookie twice.
    *f = (ComFactory){0};
    factory_busy++;
    com_release(object);
    factory_busy--;
}
static u32 com_revoke(u32 cookie) {
    if (!cookie)
        return ComArgument;
    if (factory_busy)
        return ComFailed;
    for (unsigned i = 0; i < ComRegistrations; i++) {
        ComFactory *f = factories + i;
        if (f->cookie == cookie) {
            if (f->owner != running)
                return ComSameThread;
            com_unregister(f);
            return 0;
        }
    }
    return ComArgument;
}
static void com_final_apartment(void) {
    if (factory_busy)
        fail("recursive apartment teardown", running);
    for (unsigned i = 0; i < ComRegistrations; i++)
        if (factories[i].cookie && factories[i].owner == running)
            com_unregister(factories + i);
}
static u32 com_query(u64 object, u64 iid, u64 output) {
    save(output, 8, 0);
    u32 result = call_guest4(interface_method(object, 0), object, iid, output, 0);
    if ((int)result < 0)
        save(output, 8, 0);
    else if (!load(output, 8))
        return ComFailed;
    return result;
}
static u32 com_instantiate(u64 object, const u64 *a) {
    // QI may return a different pointer. Keep the factory reference
    // alive across CreateInstance even if the server revokes itself.
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    if (top < STACK_AT(running) + 1024 || top > stack_top(running))
        return 0x800703e9u;
    u64 iid = *sp = (top - 32) & ~15ul;
    save(iid, 8, 1); // IID_IClassFactory
    save(iid + 8, 8, 0x46000000000000c0ul);
    u32 result = com_query(object, iid, iid + 16);
    u64 factory = load(iid + 16, 8);
    *sp = top;
    if ((int)result < 0)
        return result;
    result = call_guest4(interface_method(factory, 3), factory, a[1], a[3], a[4]);
    com_release(factory);
    if ((int)result < 0)
        save(a[4], 8, 0);
    else if (!load(a[4], 8))
        return ComFailed;
    return result;
}
static u32 shell_activation(int create, int link, const u64 *a);
static u32 com_factory_api(unsigned api, const u64 *a) {
    u32 kind, qualifier;
    if (!com_apartment(&kind, &qualifier))
        return ComNotInitialized;
    if (api == ApiCoRegisterClassObject)
        return com_register(a);
    if (api == ApiCoRevokeClassObject)
        return com_revoke(a[0]);
    int create = api == ApiCoCreateInstance;
    if (!create && api != ApiCoGetClassObject)
        return ComNotImplemented;
    if (!a[0] || !a[3] || !a[4])
        return ComPointer;
    u64 first = load(a[0], 8), last = load(a[0] + 8, 8);
    access_at(a[3], 16, R);
    save(a[4], 8, 0);
    u32 context = (u32)a[create ? 2 : 1];
    if (!context)
        return ComArgument;
    if ((!create && a[2]) || (context & ~0x17u))
        return ComNotImplemented;
    if (!(context & 1))
        return ComUnregistered;
    for (unsigned i = 0; i < ComRegistrations; i++) {
        ComFactory *f = factories + i;
        if (!f->cookie || f->first != first || f->last != last ||
            threads[f->owner].state == Terminated)
            continue;
        if (f->owner != running)
            return ComSameThread;
        u64 object = f->object;
        return create ? com_instantiate(object, a) : com_query(object, a[3], a[4]);
    }
    if ((first == 0x21400 || first == 0x21401) && last == 0x46000000000000c0ul)
        return shell_activation(create, first == 0x21401, a);
    return ComUnregistered;
}
