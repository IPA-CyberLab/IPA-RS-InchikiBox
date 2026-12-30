// Process-private IOCPs. The broker handles only integer tokens, including
// the value to copy back as lpOverlapped. It can never dereference that value.
enum {
    PortSlots = 16,
    PortPackets = 64,
    PortEntrySize = 32,
    PortDeferred = 0x50434f49u,
    PortAbandoned = 735,
    FileSkipPacket = 1,
    FileSkipSignal = 2,
    DiskPositionMask = 3,
    DiskWithContext = 4,
    DiskWithRoutine = 8,
    DiskWaitStatus = 16,
    PipeNative = 32,
    DiskPortWarning = 64,
    DiskReadConflict = 128, // reply only, synchronous read completed without data
    DiskCached = 256        // reply only, synchronous cached transfer
};
#define PORT_WAIT_BASE 0xfffffffff2000000ul
_Static_assert(PortEntrySize *PortPackets <= FileBytes, "port reply fits one message");
typedef struct {
    u64 key, context;
    u32 status, bytes;
    u32 binding, native_slot; // 1+slot only for deferred NT pipe status
} PortEntry;
typedef struct IoPort {
    unsigned owner, refs, limit, head, count, reserved;
    PortEntry queue[PortPackets];
    u8 origin[PortPackets]; // 1+owner-local wait packet slot, zero for I/O
} IoPort;
