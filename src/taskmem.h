// OLE task memory lives in the existing bounded guest arena. The block
// kind prevents a caller from freeing another allocator's allocation.
#pragma once
static u64 task_alloc(u64 bytes) {
    Block *block = allocate(bytes, TaskAllocation);
    return block ? address_of(block) : 0;
}
static u64 task_api(unsigned id, const u64 *a) {
    if (id == ApiCoTaskMemAlloc)
        return task_alloc(a[0]);
    if (id != ApiCoTaskMemFree && id != ApiCoTaskMemRealloc)
        fail("task memory API", id);
    if (!a[0])
        return id == ApiCoTaskMemFree ? 0 : task_alloc(a[1]);
    Block *block = by_handle(a[0]);
    if (!block || block->kind != TaskAllocation)
        fail("invalid COM task pointer", a[0]);
    if (id == ApiCoTaskMemFree || !a[1]) {
        discard(block);
        return 0;
    }
    return resize_heap(block, a[1], 0);
}
