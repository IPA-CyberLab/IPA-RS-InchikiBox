// SHCreateMemStream owns a private copy. Clones share bytes, not cursors.
// Calls never yield to a guest callback with a backing-store pointer live.
// The interpreter serializes operations even for different guest threads.
enum {
    MemoryStreamLimit = 65536,
    StorageBadFunction = 0x80030001u,
    StorageBadPointer = 0x80030009u,
    StorageBadParameter = 0x80030057u,
    StorageFull = 0x80030070u,
    StorageBadFlag = 0x800300ffu
};
typedef struct {
    unsigned views, bytes;
} StreamStorage;
static StreamStorage stream_backing[MemoryStreams];
static u32 stream_positions[ComObjectCount];
static ComObject *memory_stream_at(u64 value) {
    u64 offset = value - COM_OBJECTS;
    if (offset >= 8 * ComObjectCount || (offset & 7))
        return 0;
    ComObject *object = com_objects + offset / 8;
    return object->refs && object->kind == MemoryStreamKind ? object : 0;
}
static unsigned *memory_position(ComObject *o) {
    return stream_positions + (o - com_objects);
}
static u8 *worker_span_data(unsigned index) {
    return pixel_pool + worker_spans[index].offset;
}
// Reserve complete pages without changing an existing allocation on error.
// The old allocation stays occupied while looking for a new one.
static int worker_span_size(unsigned index, unsigned bytes, unsigned retained) {
    WorkerSpan *p = worker_spans + index;
    unsigned room = (bytes + Page - 1) & ~(Page - 1);
    if (room > p->committed) {
        unsigned offset = 0;
        if (!pixel_range(&offset, room))
            return 0;
        if (retained)
            memcpy(pixel_pool + offset, worker_span_data(index), retained);
        p->offset = offset;
    }
    p->committed = room;
    return 1;
}
static u32 memory_size(unsigned index, u64 size) {
    StreamStorage *s = stream_backing + index;
    if (size > 0xffffffffu)
        return StorageBadFunction;
    if (size > MemoryStreamLimit || !worker_span_size(index, size, s->bytes))
        return StorageFull;
    // Reallocation and writes beyond EOF must never reveal prior contents.
    if (size > s->bytes)
        memset(worker_span_data(index) + s->bytes, 0, size - s->bytes);
    s->bytes = size;
    return 0;
}
static u64 memory_stream_view(unsigned index, unsigned pos) {
    ComObject *o = com_allocate(MemoryStreamKind);
    if (!o)
        return 0;
    stream_backing[index].views++;
    o->principal = index;
    *memory_position(o) = pos;
    return com_address(o);
}
static u64 shell_memory_stream(u64 input, u32 n) {
    if (n > MemoryStreamLimit || (!input && n))
        return 0;
    for (unsigned i = 0; i < MemoryStreams; i++) {
        if (stream_backing[i].views)
            continue;
        if (memory_size(i, n))
            return 0;
        u64 result = memory_stream_view(i, 0);
        if (!result) {
            memory_size(i, 0);
            return 0;
        }
        if (n)
            memcpy(worker_span_data(i), access_at(input, n, R), n);
        return result;
    }
    return 0;
}
static void memory_stream_close(ComObject *o) {
    unsigned index = o->principal;
    if (!--stream_backing[index].views)
        memory_size(index, 0);
}
static u32 memory_seek(ComObject *o, u64 delta, u32 origin, u64 result) {
    unsigned *cursor = memory_position(o);
    u64 start = origin == 2 ? stream_backing[o->principal].bytes : origin == 1 ? *cursor : 0;
    if (origin > 2)
        return StorageBadParameter;
    if ((delta >> 63 && 0ul - delta > start) || start + delta > 0xffffffffu)
        return StorageBadFunction;
    *cursor = start + delta;
    if (result)
        save(result, 8, *cursor);
    return 0;
}
static u32 memory_write_room(ComObject *o, unsigned count) {
    u64 end = (u64)*memory_position(o) + count;
    if (!count || end <= stream_backing[o->principal].bytes)
        return 0;
    return memory_size(o->principal, end);
}
static u32 memory_copy_to(ComObject *src, u64 output, u64 count, u64 read, u64 written) {
    ComObject *dst = memory_stream_at(output);
    if (!output)
        return StorageBadPointer;
    if (!dst || dst == src)
        return ComNotImplemented;
    unsigned *from = memory_position(src), *to = memory_position(dst);
    unsigned end = stream_backing[src->principal].bytes;
    unsigned length = *from >= end ? 0 : end - *from;
    if (count < length)
        length = count;
    u32 error = memory_write_room(dst, length);
    if (error)
        return error;
    if (length) {
        // Clones can overlap. Resolve both addresses after any growth.
        memmove(worker_span_data(dst->principal) + *to, worker_span_data(src->principal) + *from,
                length);
        *from += length;
        *to += length;
    }
    if (read)
        save(read, 8, length);
    if (written)
        save(written, 8, length);
    // A short transfer still succeeds if the shell stream supplied data.
    return count && !length;
}
static u32 memory_stream_call(ComObject *o, unsigned slot, const u64 *a) {
    unsigned index = o->principal;
    StreamStorage *s = stream_backing + index;
    unsigned *cursor = memory_position(o);
    if (slot == 3 || slot == 4) {
        unsigned count = a[2], n = count;
        if (count && !a[1])
            return StorageBadPointer;
        if (slot == 3) {
            unsigned left = *cursor >= s->bytes ? 0 : s->bytes - *cursor;
            if (n > left)
                n = left;
            if (n)
                memcpy(access_at(a[1], n, W), worker_span_data(index) + *cursor, n);
        } else if (n) {
            u32 error = memory_write_room(o, n);
            if (error) {
                if (a[3])
                    save(a[3], 4, 0);
                return error;
            }
            memcpy(worker_span_data(index) + *cursor, access_at(a[1], n, R), n);
        }
        *cursor += n;
        if (a[3])
            save(a[3], 4, n);
        // SHCreateMemStream differs from the general ISequentialStream
        // convention. The count distinguishes short and complete reads.
        return count && !n;
    }
    if (slot == 5)
        return memory_seek(o, a[1], a[2], a[3]);
    if (slot == 6)
        return memory_size(index, a[1]);
    if (slot == 7)
        return memory_copy_to(o, a[1], a[2], a[3], a[4]);
    if (slot == 8) {
        // Direct-mode writes are visible immediately to every view.
        if ((u32)a[1])
            return StorageBadFlag;
        return s->views && s->bytes <= worker_spans[index].committed ? 0 : ComFailed;
    }
    if (slot == 12) {
        if (!a[1])
            return StorageBadPointer;
        if ((u32)a[2] > 1)
            return StorageBadFlag;
        u8 *info = access_at(a[1], 80, W);
        memset(info, 0, 80);
        encode(info + 8, 4, 2); // STGTY_STREAM
        encode(info + 16, 8, s->bytes);
        encode(info + 48, 4, 2); // STGM_READWRITE
        return 0;
    }
    if (slot == 13) {
        if (!a[1])
            return ComPointer;
        u64 copy = memory_stream_view(index, *cursor);
        save(a[1], 8, copy);
        return copy ? 0 : ComNoMemory;
    }
    return ComNotImplemented;
}
