// Private guest memory only. A synchronous API call cannot switch guest
// threads or dispatch callbacks. Cross-process section views are rejected
// by the regular API argument checks, not accessed via host atomics.
static u8 *list_node(u64 address, int access) {
    if (!address || (address & 15))
        fail("SLIST entry alignment", address);
    return access_at(address, 16, access);
}
static u64 list_api(unsigned id, const u64 *a) {
    if (a[0] & 15)
        fail("SLIST header alignment", a[0]);
    if (id == ApiInitializeSListHead) {
        memset(access_at(a[0], 16, W), 0, 16);
        return 0;
    }
    u8 *header = access_at(a[0], 16, id == ApiQueryDepthSList ? R : R | W);
    u64 word = decode(header, 8), first = decode(header + 8, 8);
    unsigned depth = (u16)word;
    if (id == ApiQueryDepthSList)
        return depth;
    if ((first & 15) || !!depth != !!first || (first && first == a[0]))
        fail("invalid SLIST header", a[0]);
    if (id == ApiInterlockedFlushSList) {
        encode(header, 8, word - depth);
        encode(header + 8, 8, 0);
        return first;
    }
    if (id == ApiInterlockedPopEntrySList) {
        if (!first)
            return 0;
        u64 next = decode(list_node(first, R), 8);
        if ((next & 15) || next == first || next == a[0] || !!next != (depth > 1))
            fail("invalid SLIST link", next);
        encode(header, 8, word - 1);
        encode(header + 8, 8, next);
        return first;
    }
    int batch = id == ApiInterlockedPushListSListEx;
    if (!batch && id != ApiInterlockedPushEntrySList)
        fail("SLIST API", id);
    u32 count = batch ? a[3] : 1;
    if (!count || count > 65535 - depth)
        fail("SLIST depth limit", count);
    u64 tail = a[1];
    for (unsigned i = 1; i < count; i++) {
        if (tail == a[0] || tail == first || tail == a[2])
            fail("invalid SLIST batch", tail);
        tail = decode(list_node(tail, R), 8);
    }
    if (tail == a[0] || tail == first || (batch && tail != a[2]))
        fail("invalid SLIST tail", tail);
    u8 *last = list_node(tail, W);
    encode(last, 8, first);
    // Win64 observations differ by guest ISA, independent of the host.
    // A batch advances the sequence once, not once per linked node.
    encode(header, 8, word + (arm ? 0 : 0x20000) + count);
    encode(header + 8, 8, a[1]);
    return first;
}
#include "workerseed.h"
static u64 runtime_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiRtlPcToFileHeader: {
        Module *image = module_at(a[0]);
        u64 base = image && a[0] - image->va < image->extent ? image->va : 0;
        save(a[1], 8, base);
        return base;
    }
    case ApiIsDebuggerPresent:
        return load(PEB + 2, 1);
    case ApiOutputDebugStringW:
    case ApiOutputDebugStringA:
        // These are void. No application or system debugger is attached to
        // this session. The writable BeingDebugged flag cannot attach one.
        // No receiver means no conversion, stream, broker request or log.
        return 0;
    case ApiEncodePointer:
    case ApiDecodePointer: {
        if (!pointer_mask)
            fail("uninitialized pointer encoding", id);
        unsigned shift = 1 + (pointer_mask & 31);
        if (id == ApiEncodePointer) {
            u64 masked = a[0] ^ pointer_mask;
            return masked >> shift | masked << (64 - shift);
        }
        return (a[0] << shift | a[0] >> (64 - shift)) ^ pointer_mask;
    }
    default:
        return list_api(id, a);
    }
}
