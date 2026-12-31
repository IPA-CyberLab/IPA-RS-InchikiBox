// Storage is distinct from the COM identities which keep it alive. Each
// open buffer or reference holds one share, irrespective of its views.
enum { RtClosed = 0x80000013u };
#include "winclose.h"
static Block *rt_buffer_block(u64 handle) {
    Block *block = by_handle(handle);
    if (!block || block->kind != WinRtBuffer || !block->rt_refs)
        fail("WinRT buffer storage", handle);
    return block;
}
static void rt_buffer_destroy(RtObject *object) {
    if (!object->buffer.data)
        return;
    if (object->type == RtMemory || object->type == RtMemRef) {
        if (rt_close_thread(object))
            fail("WinRT final release across callback threads", object->faces[0]);
        object->buffer.closing = 1;
        rt_drain(object);
    }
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
        // The stream receives all capacity bytes but starts with no
        // bytes published through IBuffer.Length.
    }
    save(out, 8, rt_address(object, 0));
    return 0;
}
static u32 rt_buffer_share(unsigned type, RtObject *source, u64 out) {
    if (!out)
        return ComPointer;
    save(out, 8, 0);
    if (!source->buffer.data || source->buffer.closing) {
        if (type != RtMemRef)
            return RtClosed;
        // A closed MemoryBuffer still produces a distinct empty reference.
        // Its older references keep their own shares until they close.
        RtObject *empty = rt_new(type);
        if (!empty)
            return ComNoMemory;
        empty->buffer.parent = ComObjectCount;
        save(out, 8, rt_address(empty, 0));
        return 0;
    }
    Block *block = rt_buffer_block(source->buffer.data);
    if (block->rt_refs == ~0u)
        return ComNoMemory;
    RtObject *object = rt_new(type);
    if (!object)
        return ComNoMemory;
    ++block->rt_refs;
    if (type == RtMemRef)
        object->buffer.parent = source->faces[0];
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
    if (slot == 6) {
        if (src->buffer.closing)
            return rt_buffer_create(RtBuffer, 0, out, 0);
        return rt_buffer_create(RtBuffer, src->buffer.capacity, out, src->buffer.data);
    }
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
        if (b->buffer.closing || !b->buffer.data)
            return 0;
        u32 status = rt_close_thread(b);
        if (status)
            return status;
        rt_hold(b);
        rt_buffer_destroy(b);
        rt_unhold(b);
        return 0;
    }
    if (kind == MemoryReferenceKind && slot != 6)
        return slot == 7 ? rt_subscribe(b, a[1], a[2]) : rt_unsubscribe(b, a[1]);
    if (kind == MemoryBytesKind) {
        if (!a[1] || !a[2])
            return ComPointer;
        save(a[1], 8, b->buffer.data);
        save(a[2], 4, b->buffer.capacity);
        return 0;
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
    return 0;
}
