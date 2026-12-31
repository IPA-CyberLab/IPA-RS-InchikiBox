// Private guest virtual ranges, never executable by the host. A guest address
// is reduced to a checked byte offset before any host pointer is formed.
#define PROCESS_HEAP (STACK + 0x100000ul)
#define HEAP_BASE (PROCESS_HEAP + 0x10000ul)
#define VIRTUAL_BASE (STACK + 0x400000ul)
#define MOVABLE_BASE (STACK + 0x1000000ul)
enum {
    HeapBytes = 1 << 20,
    MaxBlocks = 512,
    VirtualPages = 512,
    VirtualBytes = VirtualPages * Page
};
enum {
    PlainHeap,
    GlobalFixed,
    GlobalMovable,
    LocalFixed,
    LocalMovable,
    EnvironmentCopy,
    RtlWideBuffer,
    RtlByteBuffer,
    TaskAllocation,
    CrtAllocation,
    UcrtAllocation,
    CrtStorage,
    NetAddressList,
    DnsRecordList,
    AutomationString,
    MsiCallbackText,
    SidAllocation,
    NetApiAllocation,
    PolicyAllocation,
    MibTableAllocation,
    SspiAllocation,
    WorkAllocation,
    SessionAllocation,
    WinString,
    WinStringBuffer,
    WinRtBuffer,
    WinRtValues,
    ThreadNameStorage
};
typedef struct {
    u64 handle;
    u32 offset, size, span;
    u8 kind, locks, owned, heap;
    u32 rt_refs;
} Block;
static u8 *pool;
static Block blocks[MaxBlocks];
static unsigned block_count;
static Block *containing(u64 off) {
    unsigned first = 0, end = block_count;
    while (first < end) {
        unsigned mid = (first + end) / 2;
        Block *b = &blocks[mid];
        if (off < b->offset)
            end = mid;
        else if (off - b->offset >= b->span)
            first = mid + 1;
        else
            return b;
    }
    return 0;
}
enum { GuardPage = 0x100 };
typedef struct {
    u16 owner; // index of first page + 1, zero for a free page
    u16 initial, protect;
} VirtualPage;
// Fixed maxima bound the metadata. Large executables can be given
// smaller backing stores by the launcher before any PE fields are read.
static unsigned heap_capacity = HeapBytes, private_pages = VirtualPages;
static VirtualPage virtual_pages[VirtualPages];
static u8 *private_bytes;
static unsigned virtual_mode(unsigned protect) {
    switch (protect) {
    case 2:
        return R;
    case 4:
        return R | W;
    case 16:
        return X;
    case 32:
        return R | X;
    default:
        return 0;
    }
}
#include "sparse.h"
static int virtual_access(u64 off, u64 n, unsigned mode) {
    if (!n || off >= dense_limit() * Page || n > dense_limit() * Page - off)
        return 0;
    for (unsigned i = off / Page; i <= (off + n - 1) / Page; i++)
        if ((virtual_mode(virtual_pages[i].protect) & mode) != mode)
            return 0;
    return 1;
}
