// The WinRT projection is process-local. A runtime identity has one
// reference count, even when its interfaces use distinct guest tables.
typedef struct {
    u64 first, last;
} RtIid;
enum {
    RtBufferFactory,
    RtBuffer,
    RtMemoryFactory,
    RtMemory,
    RtMemRef,
    RtValueFactory,
    RtValue,
    RtWeak,
    RtTypes,
    RtFaces = 3
};
static const u16 rt_buffer_name[] = u"Windows.Storage.Streams.Buffer";
static const u16 rt_memory_name[] = u"Windows.Foundation.MemoryBuffer";
static const u16 rt_value_name[] = u"Windows.Foundation.PropertyValue";
typedef struct {
    unsigned kind;
    RtIid id;
} RtInterface;
typedef struct {
    const u16 *name;
    unsigned length;
    RtInterface entries[RtFaces];
} RtClass;
#define RT_NAME(s) s, sizeof(s) / 2 - 1
#define RT_ACTIVATION                                                                              \
    {                                                                                              \
        ActivationFactoryKind, {                                                                   \
            0x35, 0x46000000000000c0ul                                                             \
        }                                                                                          \
    }
#define RT_CLOSABLE                                                                                \
    {                                                                                              \
        ClosableKind, {                                                                            \
            0x40267fa430d5a829ul, 0x9ea94eae5bd7bb83ul                                             \
        }                                                                                          \
    }
#define RT_WEAK_SOURCE                                                                             \
    {                                                                                              \
        WeakSourceKind, {                                                                          \
            0x38, 0x46000000000000c0ul                                                             \
        }                                                                                          \
    }
static const RtClass rt_classes[RtTypes] = {
    [RtBufferFactory] = {RT_NAME(rt_buffer_name),
                         {RT_ACTIVATION,
                          {BufferFactoryKind, {0x484bc10f71af914dul, 0x273a3b62bc1450bcul}},
                          {BufferStaticsKind, {0x475ad716e901e65bul, 0x41e7b12972af0aa9ul}}}},
    [RtBuffer] = {RT_NAME(rt_buffer_name),
                  {{BufferKind, {0x11dfbc53905a0fe0ul, 0xda86c64f1e00498cul}},
                   RT_WEAK_SOURCE,
                   {BufferBytesKind, {0x11dfbc53905a0feful, 0xda86c64f1e00498cul}}}},
    [RtMemoryFactory] = {RT_NAME(rt_memory_name),
                         {RT_ACTIVATION,
                          {MemoryFactoryKind, {0x11e4245bfbc4dd2bul, 0xf80c2623946898aful}}}},
    [RtMemory] = {RT_NAME(rt_memory_name),
                  {{MemoryKind, {0x11e4245bfbc4dd2aul, 0xf80c2623946898aful}}, RT_CLOSABLE}},
    [RtMemRef] = {RT_NAME(rt_memory_name),
                  {{MemoryReferenceKind, {0x11e4245bfbc4dd29ul, 0xf80c2623946898aful}},
                   RT_CLOSABLE,
                   {MemoryBytesKind, {0x4d444dba5b0d3235ul, 0x4dd04f0e1d8f5e86ul}}}},
    [RtValueFactory] = {RT_NAME(rt_value_name),
                        {RT_ACTIVATION,
                         {PropertyStaticsKind, {0x4ff4d932629bdbc8ul, 0x58e8c1c5968db996ul}}}},
    [RtValue] = {RT_NAME(rt_value_name),
                 {{PropertyKind, {0x40e975544bd682ddul, 0x627ede4e65829b9aul}}, RT_WEAK_SOURCE}},
    [RtWeak] = {0, 0, {{WeakKind, {0x37, 0x46000000000000c0ul}}}}};
#undef RT_WEAK_SOURCE
#undef RT_CLOSABLE
#undef RT_ACTIVATION
#undef RT_NAME
typedef struct {
    unsigned refs, type, holds;
    u16 faces[RtFaces], peer;
    union {
        struct {
            u64 data;
            u32 capacity, length;
        } buffer;
        struct {
            u8 data[16];
            u32 type, count;
        } value;
    };
} RtObject;
static RtObject rt_objects[ComObjectCount];

static RtIid rt_read_iid(u64 iid) {
    const u8 *id = access_at(iid, 16, R);
    return (RtIid){decode(id, 8), decode(id + 8, 8)};
}
static int rt_iid_equal(RtIid a, RtIid b) {
    return a.first == b.first && a.last == b.last;
}
static int rt_face(const RtClass *c, RtIid iid) {
    if (c == rt_classes + RtWeak)
        return rt_iid_equal(iid, (RtIid){0, 0x46000000000000c0ul}) ||
                       rt_iid_equal(iid, c->entries[0].id)
                   ? 0
                   : -1;
    if (rt_iid_equal(iid, (RtIid){0, 0x46000000000000c0ul}) ||                    // IUnknown
        rt_iid_equal(iid, (RtIid){0x4c6ab12daf86e2e0ul, 0x901e1065aad75a9cul}) || // IInspectable
        rt_iid_equal(iid, (RtIid){0x49e0e9cc94ea2b94ul, 0x905b8fca64eeffc0ul}))   // IAgileObject
        return 0;
    for (unsigned i = 0; i < RtFaces; ++i)
        if (c->entries[i].kind && rt_iid_equal(iid, c->entries[i].id))
            return i;
    return -1;
}
static RtObject *rt_new(unsigned type) {
    ComObject *base = com_allocate(rt_classes[type].entries[0].kind);
    if (!base)
        return 0;
    unsigned first = base - com_objects;
    base->principal = first;
    RtObject *object = rt_objects + first;
    *object = (RtObject){.refs = 1,
                         .type = type,
                         .faces = {first, ComObjectCount, ComObjectCount},
                         .peer = ComObjectCount};
    return object;
}
static u64 rt_address(RtObject *object, unsigned face) {
    if (face >= RtFaces || object->faces[face] >= ComObjectCount)
        fail("missing WinRT interface", face);
    return com_address(com_objects + object->faces[face]);
}
static unsigned pv_reference(const RtObject *object, RtIid *id);
static u32 rt_open(RtObject *object, unsigned face, u64 out) {
    if (object->faces[face] == ComObjectCount) {
        unsigned kind = rt_classes[object->type].entries[face].kind;
        if (object->type == RtValue && face == 2) {
            RtIid id;
            kind = pv_reference(object, &id);
        }
        if (!kind)
            return ComNoInterface;
        ComObject *view = com_allocate(kind);
        if (!view)
            return ComNoMemory;
        view->principal = object->faces[0];
        object->faces[face] = view - com_objects;
    }
    save(out, 8, rt_address(object, face));
    return 0;
}
static RtObject *rt_inspectable(u64 address) {
    u64 off = address - COM_OBJECTS;
    if ((off & 7) || off >= ComObjectCount * 8u)
        return 0;
    ComObject *view = com_objects + off / 8;
    if (!view->refs || view->kind < ActivationFactoryKind || view->kind == BufferBytesKind ||
        view->kind == MemoryBytesKind || view->kind == WeakKind || view->kind == WeakSourceKind)
        return 0;
    RtObject *object = rt_objects + view->principal;
    return object->refs ? object : 0;
}
// Releasing nested inspectable arrays must not consume one host stack
// frame per guest object. Only the final reference enqueues an identity.
typedef struct {
    unsigned count;
    u16 index[ComObjectCount];
} RtPending;
static void rt_drop(RtObject *object, RtPending *dead) {
    if (object->refs <= object->holds)
        fail("WinRT reference underflow", object->faces[0]);
    if (!--object->refs) {
        if (dead->count == ComObjectCount)
            fail("WinRT release queue", object->faces[0]);
        dead->index[dead->count++] = object->faces[0];
    }
}
static void rt_collect(RtPending *dead);
static void rt_release(RtObject *object) {
    RtPending dead;
    dead.count = 0;
    rt_drop(object, &dead);
    rt_collect(&dead);
}
static int rt_name_equal(HStringView name, const RtClass *c) {
    if (name.count != c->length)
        return 0;
    const u8 *s = access_at(name.data, name.count * 2, R);
    for (unsigned i = 0; i < c->length; ++i)
        if (decode(s + 2 * i, 2) != c->name[i])
            return 0;
    return 1;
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
    for (unsigned type = 0; type < RtTypes; ++type) {
        const RtClass *c = rt_classes + type;
        if (c->entries[0].kind != ActivationFactoryKind || !rt_name_equal(name, c))
            continue;
        if (!factory)
            return ComNotImplemented; // No default constructor on these classes.
        int face = rt_face(c, rt_read_iid(a[1]));
        if (face < 0)
            return ComNoInterface;
        RtObject *object = rt_new(type);
        if (!object)
            return ComNoMemory;
        u32 hr = rt_open(object, face, out);
        if (hr)
            rt_release(object);
        return hr;
    }
    return ComUnregistered;
}
static u32 rt_name_string(u64 out, const RtClass *c) {
    if (!out)
        return ComPointer;
    if (c->entries[0].kind == ActivationFactoryKind && c != rt_classes + RtValueFactory)
        return hstr_out(out, 0, 0x8000000eu); // E_ILLEGAL_METHOD_CALL
    Block *block;
    u32 status = hstr_allocate(c->length, 0, &block);
    if (status)
        return hstr_out(out, 0, status);
    memcpy(pool + block->offset + HsPrefix, c->name, 2 * c->length);
    return hstr_out(out, address_of(block), 0);
}
static u32 rt_iids(const RtObject *object, u64 count, u64 out) {
    const RtClass *c = rt_classes + object->type;
    if (!count || !out)
        return ComPointer;
    save(count, 4, 0);
    save(out, 8, 0);
    RtIid ids[RtFaces];
    unsigned n = 0;
    for (unsigned i = 0; i < RtFaces; i++) {
        unsigned kind = c->entries[i].kind;
        if (kind && kind != MemoryBytesKind && kind != BufferBytesKind)
            ids[n++] = c->entries[i].id;
    }
    if (object->type == RtValue && pv_reference(object, ids + n))
        n++;
    u64 storage = task_alloc(16 * n);
    if (!storage)
        return ComNoMemory;
    for (unsigned i = 0; i < n; ++i) {
        save(storage + 16 * i, 8, ids[i].first);
        save(storage + 16 * i + 8, 8, ids[i].last);
    }
    save(count, 4, n);
    save(out, 8, storage);
    return 0;
}
#include "winbuffer.h"
#include "winproperty.h"
static void rt_collect(RtPending *dead) {
    while (dead->count) {
        RtObject *object = rt_objects + dead->index[--dead->count];
        if (object->peer != ComObjectCount)
            rt_objects[object->peer].peer = ComObjectCount;
        if (object->type == RtMemRef) {
            if (rt_close_thread(object))
                fail("WinRT final release across callback threads", object->faces[0]);
            // Permit the handler to query or retain its sender while the
            // final reference triggers Close, without recursively dropping
            // this worker-owned dispatch reference.
            object->holds = object->refs = 1;
            rt_buffer_destroy(object);
            object->holds = 0;
            if (--object->refs)
                continue;
            rt_forget_listeners(object);
        } else if (object->type == RtBuffer || object->type == RtMemory)
            rt_buffer_destroy(object);
        else if (object->type == RtValue)
            rt_value_destroy(object, dead);
        for (unsigned i = 0; i < RtFaces; i++)
            if (object->faces[i] != ComObjectCount)
                com_forget(com_objects + object->faces[i]);
        *object = (RtObject){0};
    }
}
static u32 rt_query(RtObject *object, RtIid requested, u64 out) {
    int face = rt_face(rt_classes + object->type, requested);
    save(out, 8, 0);
    if (face < 0 && object->type == RtValue) {
        RtIid id;
        if (pv_reference(object, &id) && rt_iid_equal(id, requested))
            face = 2;
    }
    if (face < 0)
        return ComNoInterface;
    if (object->refs == ~0u)
        return ComNoMemory;
    u32 hr = rt_open(object, face, out);
    if (!hr)
        ++object->refs;
    return hr;
}
// Each pair links a live target to one separately counted weak object.
// Neither link keeps its peer alive. Clear both ends before reusing a slot.
static u32 rt_weak(RtObject *object, unsigned kind, const u64 *a) {
    if (!a[1])
        return ComPointer;
    if (kind == WeakKind) {
        if (!a[2])
            return ComPointer;
        if (object->peer == ComObjectCount) {
            save(a[2], 8, 0);
            return 0;
        }
        return rt_query(rt_objects + object->peer, rt_read_iid(a[1]), a[2]);
    }
    save(a[1], 8, 0);
    RtObject *weak;
    if (object->peer != ComObjectCount) {
        weak = rt_objects + object->peer;
        if (weak->refs == ~0u)
            return ComNoMemory;
        ++weak->refs;
    } else {
        weak = rt_new(RtWeak);
        if (!weak)
            return ComNoMemory;
        weak->peer = object->faces[0];
        object->peer = weak->faces[0];
    }
    save(a[1], 8, rt_address(weak, 0));
    return 0;
}
static u32 rt_method(ComObject *o, unsigned slot, const u64 *a) {
    RtObject *object = rt_objects + o->principal;
    if (!object->refs)
        fail("WinRT object released during callback", a[0]);
    const RtClass *c = rt_classes + object->type;
    if (slot == 0) {
        if (!a[1] || !a[2])
            return ComPointer;
        return rt_query(object, rt_read_iid(a[1]), a[2]);
    }
    if (slot == 1) {
        if (object->refs == ~0u)
            fail("WinRT reference limit", a[0]);
        return ++object->refs;
    }
    if (slot == 2) {
        rt_release(object);
        return object->refs;
    }
    if (o->kind == WeakSourceKind || o->kind == WeakKind)
        return rt_weak(object, o->kind, a);
    // Both native byte-access interfaces derive directly from IUnknown.
    if (o->kind == BufferBytesKind || o->kind == MemoryBytesKind)
        return rt_buffer_method(object, o->kind, slot, a);
    if (slot == 3)
        return rt_iids(object, a[1], a[2]);
    if (slot == 4)
        return object->type == RtValue ? pv_name(object, a[1]) : rt_name_string(a[1], c);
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
    if (o->kind == PropertyStaticsKind)
        return rt_value_create(slot, a);
    if (o->kind == PropertyKind)
        return rt_value_get(object, slot, a);
    if (o->kind == ValueReferenceKind || o->kind == ArrayReferenceKind)
        return pv_exact(object, a);
    return rt_buffer_method(object, o->kind, slot, a);
}
