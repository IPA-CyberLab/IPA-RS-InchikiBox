// Windows.Storage.Streams.Buffer. Never store a Block pointer here:
// allocating another property or buffer may reorder the block table.
static void rt_buffer_destroy(RtObject *b) {
    if (!b->buffer.data)
        return;
    Block *block = by_handle(b->buffer.data);
    if (!block || block->kind != WinRtBuffer)
        fail("WinRT buffer storage", b->buffer.data);
    discard(block);
}
static u32 rt_buffer_method(RtObject *b, unsigned kind, unsigned slot, const u64 *a) {
    if (kind == BufferFactoryKind) {
        if (!a[2])
            return ComPointer;
        save(a[2], 8, 0);
        RtObject *object = rt_new(RtBuffer);
        if (!object)
            return ComNoMemory;
        Block *block = allocate((u32)a[1], WinRtBuffer);
        if (!block) {
            rt_release(object);
            return ComNoMemory;
        }
        object->buffer.data = address_of(block);
        object->buffer.capacity = a[1];
        save(a[2], 8, rt_address(object, 0));
        return 0;
    }
    if (kind == BufferBytesKind) {
        if (!a[1])
            return ComPointer;
        save(a[1], 8, b->buffer.data);
        return 0;
    }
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
