// One implicit fiber per guest thread. There are no host thread values
// here. A slot and its optional guest function belong to this PE process.
enum { FlsCapacity = 128 };
typedef struct {
    u64 callback, values[ThreadLimit];
    int allocated, releasing;
} FiberSlot;
static FiberSlot fiber_slots[FlsCapacity];
static u64 (*invoke_destructor)(u64, u64, u64, u64, u64);
static unsigned fls_retiring;
static void release_fiber_value(FiberSlot *slot, unsigned thread) {
    u64 value = slot->values[thread];
    slot->values[thread] = 0;
    if (!value || !slot->callback)
        return;
    // Resolve execute access again. The module may have gone away after
    // FlsAlloc. A guest address can never be a C function pointer.
    access_at(slot->callback, arm ? 4 : 1, X);
    if (!invoke_destructor)
        fail("FLS callback unavailable", slot->callback);
    invoke_destructor(slot->callback, value, 0, 0, 0);
}
static void retire_fiber(void) {
    if (fls_retiring)
        fail("nested FLS retirement", running);
    fls_retiring = 1;
    for (unsigned i = 0; i < FlsCapacity; i++) {
        FiberSlot *slot = &fiber_slots[i];
        if (slot->allocated && slot->values[running]) {
            slot->releasing = 1;
            release_fiber_value(slot, running);
            slot->releasing = 0;
        }
    }
    fls_retiring = 0;
}
static u64 fiber_api(unsigned id, u64 key, u64 value) {
    if (id == ApiFlsAlloc) {
        if (key && arm && (key & 3)) {
            last_error = 87;
            return ~0u;
        }
        if (key)
            access_at(key, arm ? 4 : 1, X);
        for (unsigned i = 0; i < FlsCapacity; i++) {
            FiberSlot *slot = &fiber_slots[i];
            if (slot->allocated)
                continue;
            slot->allocated = 1;
            slot->callback = key;
            return i + 1;
        }
        last_error = 8;
        return ~0u;
    }
    unsigned i = (u32)key - 1;
    if (i >= FlsCapacity || !fiber_slots[i].allocated)
        return error(87);
    FiberSlot *slot = &fiber_slots[i];
    if (id == ApiFlsGetValue) {
        last_error = 0;
        return slot->values[running];
    }
    if (slot->releasing)
        return error(170);
    if (id == ApiFlsSetValue) {
        if (fls_retiring && value)
            return error(50);
        slot->values[running] = value;
        return 1;
    }
    if (id != ApiFlsFree)
        fail("unknown FLS operation", id);
    // No guest thread switch inside a synchronous callback. Prevent a
    // recursive FlsFree from recycling the index during this traversal.
    slot->releasing = 1;
    for (unsigned j = 0; j < thread_count; j++)
        release_fiber_value(slot, j);
    memset(slot, 0, sizeof(*slot));
    return 1;
}
