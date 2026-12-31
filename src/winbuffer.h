// Windows.Storage.Streams.Buffer uses two views per identity. The
// IUnknown address and reference count are shared, including for the
// byte-access interface, which does not inherit IInspectable.
typedef struct {
    u64 first, last;
} RtIid;
static const RtIid rt_activation_iid = {0x35, 0x46000000000000c0ul};
static const RtIid rt_buffer_factory_iid = {0x484bc10f71af914dul, 0x273a3b62bc1450bcul};
static const RtIid rt_buffer_iid = {0x11dfbc53905a0fe0ul, 0xda86c64f1e00498cul};
static const RtIid rt_bytes_iid = {0x11dfbc53905a0feful, 0xda86c64f1e00498cul};
static const u16 rt_buffer_name[] = u"Windows.Storage.Streams.Buffer";
enum { RtNameUnits = sizeof rt_buffer_name / 2 - 1 };
typedef struct {
    u64 data;
    u32 refs, capacity, length, first, other;
} RtBuffer;
static RtBuffer rt_buffers[ComObjectCount];
static RtIid rt_read_iid(u64 iid) {
    const u8 *id = access_at(iid, 16, R);
    return (RtIid){decode(id, 8), decode(id + 8, 8)};
}
static int rt_iid_equal(RtIid a, RtIid b) {
    return a.first == b.first && a.last == b.last;
}
static int rt_buffer_face(int factory, RtIid iid) {
    if (rt_iid_equal(iid, (RtIid){0, 0x46000000000000c0ul}) ||                    // IUnknown
        rt_iid_equal(iid, (RtIid){0x4c6ab12daf86e2e0ul, 0x901e1065aad75a9cul}) || // IInspectable
        rt_iid_equal(iid, (RtIid){0x49e0e9cc94ea2b94ul, 0x905b8fca64eeffc0ul}) || // IAgileObject
        rt_iid_equal(iid, factory ? rt_activation_iid : rt_buffer_iid))
        return 0;
    if (rt_iid_equal(iid, factory ? rt_buffer_factory_iid : rt_bytes_iid))
        return 1;
    return -1;
}
static u32 rt_new_buffer(int factory, unsigned face, u32 capacity, u64 out) {
    if (!out)
        return ComPointer;
    save(out, 8, 0);
    ComObject *base = com_allocate(factory ? ActivationFactoryKind : BufferKind);
    if (!base)
        return ComNoMemory;
    ComObject *other = com_allocate(factory ? BufferFactoryKind : BufferBytesKind);
    if (!other) {
        com_forget(base);
        return ComNoMemory;
    }
    Block *block = factory ? 0 : allocate(capacity, WinRtBuffer);
    if (!factory && !block) {
        com_forget(base);
        com_forget(other);
        return ComNoMemory;
    }
    unsigned first = base - com_objects;
    base->principal = other->principal = first;
    rt_buffers[first] = (RtBuffer){.data = block ? address_of(block) : 0,
                                   .refs = 1,
                                   .capacity = capacity,
                                   .first = first,
                                   .other = other - com_objects};
    save(out, 8, com_address(face ? other : base));
    return 0;
}
static void rt_buffer_destroy(RtBuffer *b) {
    if (b->data) {
        Block *block = by_handle(b->data);
        if (!block || block->kind != WinRtBuffer)
            fail("WinRT buffer storage", b->data);
        discard(block);
    }
    com_forget(com_objects + b->other);
    com_forget(com_objects + b->first);
    *b = (RtBuffer){0};
}
// No host registration, paths, service launch or external activation.
static u32 rt_activation(unsigned id, const u64 *a) {
    int factory = id == ApiRoGetActivationFactory;
    u64 out = a[factory ? 2 : 1];
    if (!out || (factory && !a[1]))
        return ComPointer;
    save(out, 8, 0);
    u32 kind, qualifier;
    if (!com_apartment(&kind, &qualifier))
        return ComNotInitialized;
    HStringView name = hstr_view(a[0]);
    if (!name.count)
        return ComArgument;
    if (name.count != RtNameUnits)
        return ComUnregistered;
    const u8 *s = access_at(name.data, name.count * 2, R);
    for (unsigned i = 0; i < RtNameUnits; ++i)
        if (decode(s + 2 * i, 2) != rt_buffer_name[i])
            return ComUnregistered;
    if (!factory)
        return ComNotImplemented; // Buffer requires the capacity constructor.
    int face = rt_buffer_face(1, rt_read_iid(a[1]));
    return face < 0 ? ComNoInterface : rt_new_buffer(1, face, 0, out);
}
static u32 rt_buffer_name_string(u64 out, int factory) {
    if (!out)
        return ComPointer;
    if (factory)
        return hstr_out(out, 0, 0x8000000eu); // E_ILLEGAL_METHOD_CALL
    Block *block;
    u32 status = hstr_allocate(RtNameUnits, 0, &block);
    if (status)
        return hstr_out(out, 0, status);
    memcpy(pool + block->offset + HsPrefix, rt_buffer_name, sizeof rt_buffer_name);
    return hstr_out(out, address_of(block), 0);
}
static u32 rt_buffer_iids(int factory, u64 count, u64 out) {
    if (!count || !out)
        return ComPointer;
    save(count, 4, 0);
    save(out, 8, 0);
    u64 storage = task_alloc(32);
    if (!storage)
        return ComNoMemory;
    RtIid list[2] = {factory ? rt_activation_iid : rt_buffer_iid,
                     factory ? rt_buffer_factory_iid : rt_bytes_iid};
    for (unsigned i = 0; i < 2; ++i) {
        save(storage + 16 * i, 8, list[i].first);
        save(storage + 16 * i + 8, 8, list[i].last);
    }
    save(count, 4, 2);
    save(out, 8, storage);
    return 0;
}
static u32 rt_buffer_method(ComObject *o, unsigned slot, const u64 *a) {
    RtBuffer *b = &rt_buffers[o->principal];
    int factory = o->kind == ActivationFactoryKind || o->kind == BufferFactoryKind;
    if (slot == 0) {
        if (!a[1] || !a[2])
            return ComPointer;
        int face = rt_buffer_face(factory, rt_read_iid(a[1]));
        save(a[2], 8, 0);
        if (face < 0)
            return ComNoInterface;
        if (b->refs == ~0u)
            return ComNoMemory;
        ++b->refs;
        save(a[2], 8, com_address(com_objects + (face ? b->other : b->first)));
        return 0;
    }
    if (slot == 1) {
        if (b->refs == ~0u)
            fail("WinRT reference limit", a[0]);
        return ++b->refs;
    }
    if (slot == 2) {
        if (!--b->refs)
            rt_buffer_destroy(b);
        return b->refs;
    }
    if (o->kind == BufferBytesKind) {
        if (!a[1])
            return ComPointer;
        save(a[1], 8, b->data);
        return 0;
    }
    if (slot == 3)
        return rt_buffer_iids(factory, a[1], a[2]);
    if (slot == 4)
        return rt_buffer_name_string(a[1], factory);
    if (slot == 5) {
        if (!a[1])
            return ComPointer;
        save(a[1], 4, 0); // BaseTrust
        return 0;
    }
    if (o->kind == ActivationFactoryKind) {
        if (!a[1])
            return ComPointer;
        save(a[1], 8, 0);
        return ComNotImplemented;
    }
    if (o->kind == BufferFactoryKind)
        return rt_new_buffer(0, 0, a[1], a[2]);
    if (slot == 8) {
        if ((u32)a[1] > b->capacity)
            return ComArgument;
        b->length = a[1];
        return 0;
    }
    if (!a[1])
        return ComPointer;
    save(a[1], 4, slot == 6 ? b->capacity : b->length);
    return 0;
}
