// Storage is distinct from the COM identities which keep it alive. Each
// open buffer or reference holds one share, irrespective of its views.
enum { RtClosed = 0x80000013u };
static Block *rt_buffer_block(u64 handle) {
    Block *block = by_handle(handle);
    if (!block || block->kind != WinRtBuffer || !block->rt_refs)
        fail("WinRT buffer storage", handle);
    return block;
}
static void rt_buffer_destroy(RtObject *object) {
    if (!object->buffer.data)
        return;
    Block *b = rt_buffer_block(object->buffer.data);
    if (!--b->rt_refs)
        discard(b);
    object->buffer.data = 0;
    object->buffer.capacity = object->buffer.length = 0;
}
static u32 rt_buffer_create(unsigned type, u32 capacity, u64 out, u64 copy) {
    if (!out)
        return ComPointer;
    save(out, 8, 0);
    RtObject *object = rt_new(type);
    if (!object)
        return ComNoMemory;
    Block *b = allocate(capacity, WinRtBuffer);
    if (!b) {
        rt_release(object);
        return ComNoMemory;
    }
    b->rt_refs = 1;
    object->buffer.data = address_of(b);
    object->buffer.capacity = capacity;
    if (copy) {
        Block *src = rt_buffer_block(copy);
        if (capacity > src->size)
            fail("WinRT copy length", capacity);
        memcpy(pool + b->offset, pool + src->offset, capacity);
        object->buffer.length = capacity;
    }
    save(out, 8, rt_address(object, 0));
    return 0;
}
static u32 rt_buffer_share(unsigned type, RtObject *source, u64 out) {
    if (!out)
        return ComPointer;
    save(out, 8, 0);
    if (!source->buffer.data)
        return RtClosed;
    Block *block = rt_buffer_block(source->buffer.data);
    if (block->rt_refs == ~0u)
        return ComNoMemory;
    RtObject *object = rt_new(type);
    if (!object)
        return ComNoMemory;
    ++block->rt_refs;
    object->buffer.data = source->buffer.data;
    object->buffer.capacity = source->buffer.capacity;
    save(out, 8, rt_address(object, 0));
    return 0;
}
static u32 rt_buffer_static(unsigned slot, u64 input, u64 out) {
    if (!out)
        return ComPointer;
    save(out, 8, 0);
    if (!input)
        return ComPointer;
    RtObject *src = rt_inspectable(input);
    if (!src)
        return ComNotImplemented;
    if (src->type != (slot == 6 ? RtMemory : RtBuffer))
        return ComNoInterface;
    if (!src->buffer.data)
        return RtClosed;
    if (slot == 6)
        return rt_buffer_create(RtBuffer, src->buffer.capacity, out, src->buffer.data);
    return rt_buffer_share(RtMemory, src, out);
}
static u32 rt_buffer_method(RtObject *b, unsigned kind, unsigned slot, const u64 *a) {
    if (kind == BufferFactoryKind || kind == MemoryFactoryKind)
        return rt_buffer_create(kind == BufferFactoryKind ? RtBuffer : RtMemory, a[1], a[2], 0);
    if (kind == BufferStaticsKind)
        return rt_buffer_static(slot, a[1], a[2]);
    if (kind == MemoryKind)
        return rt_buffer_share(RtMemRef, b, a[1]);
    if (kind == ClosableKind) {
        rt_buffer_destroy(b);
        return 0;
    }
    if (kind == MemoryReferenceKind && slot != 6)
        return ComNotImplemented; // Closed event callbacks need an apartment dispatcher.
    if (kind == MemoryBytesKind) {
        if (!a[1] || !a[2])
            return ComPointer;
        save(a[1], 8, b->buffer.data);
        save(a[2], 4, b->buffer.capacity);
        return b->buffer.data ? 0 : RtClosed;
    }
    if (kind == BufferBytesKind) {
        if (!a[1])
            return ComPointer;
        save(a[1], 8, b->buffer.data);
        return 0;
    }
    if (kind != MemoryReferenceKind && kind != BufferKind)
        fail("unknown WinRT buffer interface", kind);
    if (slot == 8) {
        if ((u32)a[1] > b->buffer.capacity)
            return ComArgument;
        b->buffer.length = a[1];
        return 0;
    }
    if (!a[1])
        return ComPointer;
    save(a[1], 4, slot == 6 ? b->buffer.capacity : b->buffer.length);
    return b->buffer.data ? 0 : RtClosed;
}
