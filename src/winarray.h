// Immutable WinRT property arrays. The interpreter cannot address their
// backing bytes. Every successful Get produces a new COM task allocation.
static void pv_array_drop(unsigned type, const u8 *data, u32 count, RtPending *dead) {
    if (type != PvString && type != PvInspectable)
        return;
    for (u32 i = 0; i < count; i++) {
        u64 handle = decode(data + 8 * i, 8);
        if (!handle)
            continue;
        if (type == PvString) {
            hstr_release(hstr_view(handle));
        } else {
            u64 off = handle - COM_OBJECTS;
            if ((off & 7) || off >= ComObjectCount * 8u)
                fail("retained WinRT array element", handle);
            rt_drop(rt_objects + com_objects[off / 8].principal, dead);
        }
    }
}
static u32 pv_array_copy(unsigned type, u32 count, const u8 *src, u8 *dst) {
    if (type != PvString && type != PvInspectable) {
        memcpy(dst, src, count * pv_width[type]);
        return 0;
    }
    for (u32 i = 0; i < count; i++) {
        u64 handle = decode(src + i * 8, 8);
        u32 hr =
            type == PvString ? hstr_retain(hstr_view(handle), &handle) : pv_retain_object(handle);
        if (hr) {
            RtPending dead;
            dead.count = 0;
            pv_array_drop(type, dst, i, &dead);
            rt_collect(&dead);
            return hr;
        }
        encode(dst + 8 * i, 8, handle);
    }
    return 0;
}
static u8 *pv_array_data(unsigned type, u32 count, u64 handle) {
    Block *b = by_handle(handle);
    if (!b || b->kind != WinRtValues || b->size != (u64)count * pv_width[type])
        fail("WinRT array storage", handle);
    return pool + b->offset;
}
static void pv_array_dispose(unsigned type, u32 count, u64 handle, RtPending *dead) {
    pv_array_drop(type, pv_array_data(type, count, handle), count, dead);
    // Releasing a string may have shifted the allocator's block table.
    discard(by_handle(handle));
}
static u32 pv_array_create(unsigned type, const u64 *a) {
    if (!a[3])
        return ComPointer;
    save(a[3], 8, 0);
    u32 count = a[1];
    u64 bytes = (u64)count * pv_width[type], handle = 0;
    if (count) {
        if (!a[2])
            return ComPointer;
        if (bytes > heap_capacity)
            return ComNoMemory;
        const u8 *src = access_at(a[2], bytes, R);
        Block *b = allocate(bytes, WinRtValues);
        if (!b)
            return ComNoMemory;
        b->owned = 1;
        handle = address_of(b);
        u32 hr = pv_array_copy(type, count, src, pool + b->offset);
        if (hr) {
            discard(by_handle(handle));
            return hr;
        }
    }
    // Acquire all references before creating the new identity. Immutable
    // arrays can therefore only hold pre-existing objects.
    RtObject *object = rt_new(RtValue);
    if (!object) {
        if (handle) {
            RtPending dead;
            dead.count = 0;
            pv_array_dispose(type, count, handle, &dead);
            rt_collect(&dead);
        }
        return ComNoMemory;
    }
    object->value.type = PvArray + type;
    object->value.count = count;
    encode(object->value.data, 8, handle);
    save(a[3], 8, rt_address(object, 0));
    return 0;
}
static u32 pv_array_get(const RtObject *object, unsigned type, const u64 *a) {
    if (!a[2])
        return ComPointer;
    save(a[1], 4, 0);
    save(a[2], 8, 0);
    if (object->value.type < PvArray)
        return PvMismatch;
    unsigned have = object->value.type - PvArray;
    if (have != type && (!pv_numeric(have) || !pv_numeric(type)))
        return PvMismatch;
    u32 count = object->value.count;
    u64 bytes = (u64)count * pv_width[type];
    u64 output = task_alloc(bytes);
    if (!output)
        return ComNoMemory;
    if (!count) {
        save(a[2], 8, output);
        return 0;
    }
    const u8 *src = pv_array_data(have, count, decode(object->value.data, 8));
    u8 *dst = access_at(output, bytes, W);
    u32 status = 0;
    if (have == type)
        status = pv_array_copy(type, count, src, dst);
    else
        for (u32 i = 0; i < count && !status; i++)
            status = pv_number(have, type, src + pv_width[have] * i, dst + pv_width[type] * i);
    if (status) {
        discard(by_handle(output));
        return status;
    }
    save(a[1], 4, count);
    save(a[2], 8, output);
    return 0;
}
