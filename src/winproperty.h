#include "winnumber.h"
// The order of the Guid and DateTime constructors differs from their
// enumeration values. The scalar getter table also skips Inspectable.
static const u8 pv_order[] = {PvEmpty, PvByte,    PvI16,    PvU16,         PvI32,
                              PvU32,   PvI64,     PvU64,    PvSingle,      PvDouble,
                              PvChar,  PvBoolean, PvString, PvInspectable, PvGuid,
                              PvDate,  PvSpan,    PvPoint,  PvSize,        PvRect};
// Parameterized IIDs depend on the complete element type, not its width.
// The table contains ABI bytes only, derived by tools/winrt-iids.cjs.
static const RtIid pv_ids[][2] = {
#include "winids.inc"
};
_Static_assert(sizeof pv_ids / sizeof *pv_ids == PvRect + 1, "WinRT type identifiers");
static unsigned pv_reference(const RtObject *object, RtIid *id) {
    if (object->type != RtValue)
        return 0;
    unsigned type = object->value.type, array = type >= PvArray;
    if (array)
        type -= PvArray;
    if (!type || type > PvRect || (!array && type == PvInspectable))
        return 0;
    *id = pv_ids[type][array];
    return array ? ArrayReferenceKind : ValueReferenceKind;
}
static u32 pv_name(const RtObject *object, u64 out) {
    if (!out)
        return ComPointer;
    static const u16 *const names[] = {0,
                                       u"UInt8",
                                       u"Int16",
                                       u"UInt16",
                                       u"Int32",
                                       u"UInt32",
                                       u"Int64",
                                       u"UInt64",
                                       u"Single",
                                       u"Double",
                                       u"Char16",
                                       u"Boolean",
                                       u"String",
                                       u"Object",
                                       u"Windows.Foundation.DateTime",
                                       u"Windows.Foundation.TimeSpan",
                                       u"Guid",
                                       u"Windows.Foundation.Point",
                                       u"Windows.Foundation.Size",
                                       u"Windows.Foundation.Rect"};
    _Static_assert(sizeof names / sizeof *names == PvRect + 1, "WinRT type names");
    unsigned type = object->value.type, array = type >= PvArray;
    if (array)
        type -= PvArray;
    if (!type || type > PvRect)
        return hstr_out(out, 0, ComNotImplemented);
    const u16 *prefix =
        array ? u"Windows.Foundation.IReferenceArray`1<" : u"Windows.Foundation.IReference`1<";
    unsigned n = 0, m = 0;
    while (prefix[n])
        n++;
    while (names[type][m])
        m++;
    Block *block;
    u32 status = hstr_allocate(n + m + 1, 0, &block);
    if (status)
        return hstr_out(out, 0, status);
    u8 *dst = pool + block->offset + HsPrefix;
    memcpy(dst, prefix, n * 2);
    memcpy(dst + n * 2, names[type], m * 2);
    encode(dst + (n + m) * 2, 2, '>');
    return hstr_out(out, address_of(block), 0);
}
static u32 pv_retain_object(u64 object) {
    // Only retain a live inspectable interface in this worker.
    if (!object)
        return 0;
    u64 off = object - COM_OBJECTS;
    if ((off & 7) || off >= ComObjectCount * 8u)
        return ComNotImplemented;
    RtObject *source = rt_inspectable(object);
    if (!source)
        return ComNoInterface;
    if (source->refs == ~0u)
        return ComNoMemory;
    ++source->refs;
    return 0;
}
#include "winarray.h"
static void rt_value_destroy(RtObject *object, RtPending *dead) {
    if (object->value.type == PvString)
        hstr_release(hstr_view(decode(object->value.data, 8)));
    else if (object->value.type >= PvArray && object->value.count)
        pv_array_dispose(object->value.type - PvArray, object->value.count,
                         decode(object->value.data, 8), dead);
}
static int pv_float_argument(unsigned type) {
    return type == PvSingle || type == PvDouble || type == PvPoint || type == PvSize ||
           type == PvRect;
}
static u32 rt_value_create(unsigned slot, const u64 *a) {
    if (slot >= 26)
        return pv_array_create(pv_order[slot - 25], a);
    unsigned type = pv_order[slot - 6];
    // ARM64 has independent integer and vector argument counters.
    // x64 uses register positions, including the implicit 'this'.
    u64 out = type == PvEmpty || (arm && pv_float_argument(type)) ? a[1]
              : arm && type == PvGuid                             ? a[3]
                                                                  : a[2];
    if (!out)
        return ComPointer;
    save(out, 8, 0);
    if (type == PvEmpty)
        return 0; // An empty value is represented by a null inspectable.
    if (type == PvInspectable) {
        if (!a[1])
            return ComArgument;
        u32 status = pv_retain_object(a[1]);
        if (!status)
            save(out, 8, a[1]);
        return status;
    }
    RtObject *object = rt_new(RtValue);
    if (!object)
        return ComNoMemory;
    object->value.type = type;
    u8 *dst = object->value.data;
    if (type == PvString) {
        u64 hold;
        u32 status = hstr_retain(hstr_view(a[1]), &hold);
        if (status) {
            rt_release(object);
            return status;
        }
        encode(dst, 8, hold);
    } else if (type == PvSingle || type == PvDouble) {
        memcpy(dst, vectors[arm ? 0 : 1], pv_width[type]);
    } else if (arm && (type == PvPoint || type == PvSize || type == PvRect)) {
        // Homogeneous aggregates consume one low single per register.
        for (unsigned i = 0; i < pv_width[type] / 4; ++i)
            memcpy(dst + 4 * i, vectors[i], 4);
    } else if (arm && type == PvGuid) {
        encode(dst, 8, a[1]);
        encode(dst + 8, 8, a[2]);
    } else if (!arm && (type == PvGuid || type == PvRect)) {
        memcpy(dst, access_at(a[1], 16, R), 16);
    } else {
        encode(dst, pv_width[type], a[1]);
    }
    save(out, 8, rt_address(object, 0));
    return 0;
}
static u32 pv_exact(const RtObject *object, const u64 *a) {
    if (!a[1])
        return ComPointer;
    unsigned type = object->value.type;
    if (type >= PvArray)
        return pv_array_get(object, type - PvArray, a);
    const u8 *src = object->value.data;
    if (type == PvString)
        return hstr_duplicate(hstr_view(decode(src, 8)), a[1]);
    unsigned width = pv_width[type];
    memcpy(access_at(a[1], width, W), src, width);
    return 0;
}
static u32 rt_value_get(const RtObject *object, unsigned slot, const u64 *a) {
    if (!a[1])
        return ComPointer;
    unsigned type = object->value.type;
    if (slot == 6) {
        save(a[1], 4, type);
        return 0;
    }
    if (slot == 7) {
        // Measured primitive and array boxes are typed references. None
        // sets the flag, even when its numeric getters allow conversions.
        RtIid id;
        if (!pv_reference(object, &id))
            return ComNotImplemented;
        save(a[1], 1, 0);
        return 0;
    }
    if (slot >= 26)
        return pv_array_get(object, pv_order[slot - 25], a);
    unsigned want = pv_order[slot - (slot >= 20 ? 6 : 7)];
    if (want != type) {
        // Failed numeric getters clear just the requested output, which
        // can be smaller than the source or followed by another variable.
        u8 converted[16] = {0};
        u32 hr = pv_number(type, want, object->value.data, converted);
        memcpy(access_at(a[1], pv_width[want], W), converted, pv_width[want]);
        return hr;
    }
    return pv_exact(object, a);
}
