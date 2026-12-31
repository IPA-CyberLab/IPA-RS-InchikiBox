// The WinRT projection is process-local. A runtime identity has one
// reference count, even when its interfaces use distinct guest tables.
typedef struct {
    u64 first, last;
} RtIid;
enum { RtBufferFactory, RtBuffer, RtValueFactory, RtValue, RtTypes };
static const u16 rt_buffer_name[] = u"Windows.Storage.Streams.Buffer";
static const u16 rt_value_name[] = u"Windows.Foundation.PropertyValue";
typedef struct {
    const u16 *name;
    unsigned length, base, other;
    RtIid ids[2];
} RtClass;
#define RT_ACTIVATION_IID                                                                          \
    { 0x35, 0x46000000000000c0ul }
static const RtClass rt_classes[RtTypes] = {
    [RtBufferFactory] = {rt_buffer_name,
                         sizeof rt_buffer_name / 2 - 1,
                         ActivationFactoryKind,
                         BufferFactoryKind,
                         {RT_ACTIVATION_IID, {0x484bc10f71af914dul, 0x273a3b62bc1450bcul}}},
    [RtBuffer] = {rt_buffer_name,
                  sizeof rt_buffer_name / 2 - 1,
                  BufferKind,
                  BufferBytesKind,
                  {{0x11dfbc53905a0fe0ul, 0xda86c64f1e00498cul},
                   {0x11dfbc53905a0feful, 0xda86c64f1e00498cul}}},
    [RtValueFactory] = {rt_value_name,
                        sizeof rt_value_name / 2 - 1,
                        ActivationFactoryKind,
                        PropertyStaticsKind,
                        {RT_ACTIVATION_IID, {0x4ff4d932629bdbc8ul, 0x58e8c1c5968db996ul}}},
    [RtValue] = {rt_value_name,
                 sizeof rt_value_name / 2 - 1,
                 PropertyKind,
                 0,
                 {{0x40e975544bd682ddul, 0x627ede4e65829b9aul}}}};
#undef RT_ACTIVATION_IID
typedef struct {
    unsigned refs, type, first, other;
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
    if (rt_iid_equal(iid, (RtIid){0, 0x46000000000000c0ul}) ||                    // IUnknown
        rt_iid_equal(iid, (RtIid){0x4c6ab12daf86e2e0ul, 0x901e1065aad75a9cul}) || // IInspectable
        rt_iid_equal(iid, (RtIid){0x49e0e9cc94ea2b94ul, 0x905b8fca64eeffc0ul}) || // IAgileObject
        rt_iid_equal(iid, c->ids[0]))
        return 0;
    if (c->other && rt_iid_equal(iid, c->ids[1]))
        return 1;
    return -1;
}
static RtObject *rt_new(unsigned type) {
    const RtClass *c = rt_classes + type;
    ComObject *base = com_allocate(c->base);
    if (!base)
        return 0;
    unsigned first = base - com_objects;
    base->principal = first;
    RtObject *object = rt_objects + first;
    *object = (RtObject){.refs = 1, .type = type, .first = first, .other = ComObjectCount};
    if (c->other) {
        ComObject *other = com_allocate(c->other);
        if (!other) {
            com_forget(base);
            *object = (RtObject){0};
            return 0;
        }
        other->principal = first;
        object->other = other - com_objects;
    }
    return object;
}
static u64 rt_address(RtObject *object, unsigned face) {
    return com_address(com_objects + (face ? object->other : object->first));
}
// Releasing nested inspectable arrays must not consume one host stack
// frame per guest object. Only the final reference enqueues an identity.
typedef struct {
    unsigned count;
    u16 index[ComObjectCount];
} RtPending;
static void rt_drop(RtObject *object, RtPending *dead) {
    if (!object->refs)
        fail("WinRT reference underflow", object->first);
    if (!--object->refs) {
        if (dead->count == ComObjectCount)
            fail("WinRT release queue", object->first);
        dead->index[dead->count++] = object->first;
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
        if (c->base != ActivationFactoryKind || !rt_name_equal(name, c))
            continue;
        if (!factory)
            return ComNotImplemented; // No default constructor on these classes.
        int face = rt_face(c, rt_read_iid(a[1]));
        if (face < 0)
            return ComNoInterface;
        RtObject *object = rt_new(type);
        if (!object)
            return ComNoMemory;
        save(out, 8, rt_address(object, face));
        return 0;
    }
    return ComUnregistered;
}
static u32 rt_name_string(u64 out, const RtClass *c) {
    if (!out)
        return ComPointer;
    if (c->base == ActivationFactoryKind)
        return hstr_out(out, 0, 0x8000000eu); // E_ILLEGAL_METHOD_CALL
    Block *block;
    u32 status = hstr_allocate(c->length, 0, &block);
    if (status)
        return hstr_out(out, 0, status);
    memcpy(pool + block->offset + HsPrefix, c->name, 2 * c->length);
    return hstr_out(out, address_of(block), 0);
}
static unsigned pv_reference(const RtObject *object, RtIid *id);
static u32 rt_iids(const RtObject *object, u64 count, u64 out) {
    const RtClass *c = rt_classes + object->type;
    if (!count || !out)
        return ComPointer;
    save(count, 4, 0);
    save(out, 8, 0);
    RtIid ids[] = {c->ids[0], c->ids[1]};
    unsigned n = c->other || pv_reference(object, ids + 1) ? 2 : 1;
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
        if (object->type == RtBuffer)
            rt_buffer_destroy(object);
        else if (object->type == RtValue)
            rt_value_destroy(object, dead);
        if (object->other != ComObjectCount)
            com_forget(com_objects + object->other);
        com_forget(com_objects + object->first);
        *object = (RtObject){0};
    }
}
static u32 rt_method(ComObject *o, unsigned slot, const u64 *a) {
    RtObject *object = rt_objects + o->principal;
    const RtClass *c = rt_classes + object->type;
    if (slot == 0) {
        if (!a[1] || !a[2])
            return ComPointer;
        RtIid requested = rt_read_iid(a[1]);
        int face = rt_face(c, requested);
        save(a[2], 8, 0);
        if (face < 0 && object->type == RtValue) {
            RtIid id;
            unsigned kind = pv_reference(object, &id);
            if (kind && rt_iid_equal(id, requested)) {
                // Allocate a typed view only when actually requested.
                if (object->other == ComObjectCount) {
                    ComObject *view = com_allocate(kind);
                    if (!view)
                        return ComNoMemory;
                    view->principal = object->first;
                    object->other = view - com_objects;
                }
                face = 1;
            }
        }
        if (face < 0)
            return ComNoInterface;
        if (object->refs == ~0u)
            return ComNoMemory;
        ++object->refs;
        save(a[2], 8, rt_address(object, face));
        return 0;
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
    // IBufferByteAccess derives directly from IUnknown.
    if (o->kind == BufferBytesKind)
        return rt_buffer_method(object, o->kind, slot, a);
    if (slot == 3)
        return rt_iids(object, a[1], a[2]);
    if (slot == 4)
        return rt_name_string(a[1], c);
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
