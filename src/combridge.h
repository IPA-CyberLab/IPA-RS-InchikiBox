// Each pair of guest pages has a read-only table followed by interpreted
// ABI stubs (RX). All object pointers remain on the first read-only page.
// Host pointers and reference counts stay private to this worker.
enum {
    DesktopKind,
    AdsUserKind,
    AdsGroupKind,
    DesktopFactoryKind,
    MemoryStreamKind,
    LinkFactoryKind,
    ShellLinkWideKind,
    PersistStreamKind,
    ShellLinkAnsiKind,
    PersistFileKind,
    ActivationFactoryKind,
    BufferFactoryKind,
    BufferKind,
    BufferBytesKind,
    BufferStaticsKind,
    MemoryFactoryKind,
    MemoryKind,
    MemoryReferenceKind,
    MemoryBytesKind,
    ClosableKind,
    WeakSourceKind,
    WeakKind,
    PropertyStaticsKind,
    PropertyKind,
    ValueReferenceKind,
    ArrayReferenceKind,
    ComKinds,
    ComSlotCount = 64,
    ComObjectStart = Page / 2,
    ComObjectCount = (Page - ComObjectStart) / 8
};
#define COM_GATE (CTRL_GATE + GateStride)
#define COM_OBJECTS (COM_TABLE + ComObjectStart)
// Number physical gates by the occupied stub, so a long WinRT interface
// does not reserve 64 gates for every short interface. The final entry
// is outside the COM range and belongs to the guard dispatcher.
enum { ComPublished = Page / GateStride, ComGateCount = ComPairs * ComPublished - 1 };
_Static_assert(ComPublished * 8 <= ComObjectStart, "COM method tables");
_Static_assert(ComKinds *ComSlotCount <= 65535, "COM method index");
static u16 com_methods[ComGateCount];
static u64 com_tables[ComKinds];
typedef struct {
    unsigned refs, kind, owner, principal;
} ComObject;
static ComObject com_objects[ComObjectCount];
static unsigned next_com_object;
static u32 com_from_win32(u32 e) {
    return e ? 0x80070000u | (e & 65535) : ComFailed;
}
static unsigned com_arity(unsigned method) {
    static const u8 factory[] = {3, 1, 1, 4, 2};
    static const u8 stream[] = {3, 1, 1, 4, 4, 4, 2, 5, 2, 1, 4, 4, 3, 2};
    static const u8 link[] = {3, 1, 1, 5, 2, 2, 3, 2, 3, 2, 3, 2, 2, 2, 2, 2, 4, 3, 3, 3, 2};
    static const u8 persist[] = {3, 1, 1, 2, 1, 2, 3, 2};
    static const u8 file[] = {3, 1, 1, 2, 1, 3, 3, 2, 2};
    static const u8 desktop[] = {3, 1, 1, 7, 4, 5, 5, 4, 4, 4, 7, 4, 6};
    // IUnknown, IDispatch, IADs and the IADsGroup extension. No slot
    // is exposed on a user for the unsupported IADsUser extension.
    static const u8 ads[] = {3, 1, 1, 2, 4, 6, 9, 2, 2, 2, 2, 2, 2,
                             1, 1, 3, 3, 3, 4, 3, 2, 2, 2, 3, 2, 2};
    unsigned slot = method % ComSlotCount, kind = method / ComSlotCount;
    if ((kind == AdsGroupKind && slot < sizeof ads) || (kind == AdsUserKind && slot < 20))
        return ads[slot];
    if ((kind == DesktopFactoryKind || kind == LinkFactoryKind) && slot < sizeof factory)
        return factory[slot];
    if ((kind == ShellLinkWideKind || kind == ShellLinkAnsiKind) && slot < sizeof link)
        return link[slot];
    static const u8 activation[] = {3, 1, 1, 3, 2, 2, 2};
    static const u8 create_buffer[] = {3, 1, 1, 3, 2, 2, 3};
    static const u8 buffer[] = {3, 1, 1, 3, 2, 2, 2, 2, 2};
    static const u8 bytes[] = {3, 1, 1, 2};
    if (kind == ActivationFactoryKind && slot < sizeof activation)
        return activation[slot];
    static const u8 statics[] = {3, 1, 1, 3, 2, 2, 3, 3};
    static const u8 reference[] = {3, 1, 1, 3, 2, 2, 2, 3, 2};
    if (kind == BufferStaticsKind && slot < sizeof statics)
        return statics[slot];
    if (kind == MemoryReferenceKind && slot < sizeof reference)
        return reference[slot];
    if ((kind == MemoryBytesKind || kind == WeakKind) && slot < 4)
        return slot == 3 ? 3 : bytes[slot];
    if ((kind == MemoryKind || kind == ClosableKind) && slot < 7)
        return slot == 6 && kind == ClosableKind ? 1 : activation[slot];
    if ((kind == BufferFactoryKind || kind == MemoryFactoryKind) && slot < sizeof create_buffer)
        return create_buffer[slot];
    if (kind == BufferKind && slot < sizeof buffer)
        return buffer[slot];
    if ((kind == BufferBytesKind || kind == WeakSourceKind) && slot < sizeof bytes)
        return bytes[slot];
    if ((kind == ValueReferenceKind || kind == ArrayReferenceKind) && slot < 7)
        return slot < 6 ? activation[slot] : kind == ValueReferenceKind ? 2 : 3;
    if (kind == PropertyStaticsKind || kind == PropertyKind) {
        if (slot < 6)
            return activation[slot];
        if (slot >= 45)
            return 0;
        if (kind == PropertyKind)
            return slot < 26 ? 2 : 3;
        // Empty, 19 scalar constructors and 19 arrays. On ARM64 a
        // GUID occupies two argument registers. Homogeneous floating
        // aggregates use vector registers, handled by the constructor.
        if (slot >= 26 || (arm && slot == 20))
            return 4;
        return slot == 6 ? 2 : 3;
    }
    if (kind == PersistFileKind && slot < sizeof file)
        return file[slot];
    if (kind == PersistStreamKind && slot < sizeof persist)
        return persist[slot];
    if (kind == MemoryStreamKind && slot < sizeof stream)
        return stream[slot];
    if (kind == DesktopKind && slot < sizeof desktop)
        return desktop[slot];
    return 0;
}
static void com_publish(unsigned request) {
    unsigned target = request >= ActivationFactoryKind;
    while (com_pages <= target) {
        unsigned pair = com_pages, next = 0;
        unsigned start = pair ? ActivationFactoryKind : 0;
        unsigned stop = pair ? ComKinds : ActivationFactoryKind;
        for (unsigned kind = start; kind < stop; ++kind) {
            // Preserve the original desktop, ADS, class factory and stream
            // table locations, including their intentionally unused gaps.
            if (kind <= MemoryStreamKind)
                next = kind * 32;
            unsigned first = next;
            com_tables[kind] = COM_TABLE + pair * ComStride + first * 8;
            for (unsigned slot = 0; slot < ComSlotCount; ++slot) {
                unsigned method = kind * ComSlotCount + slot;
                if (!com_arity(method))
                    continue;
                unsigned gate = pair * ComPublished + next;
                if (next >= ComPublished || next != first + slot || gate >= ComGateCount ||
                    com_methods[gate])
                    fail("invalid COM method span", method);
                com_methods[gate] = method + 1;
                encode(com_data + pair * Page + next * 8, 8,
                       COM_CODE + pair * ComStride + next * GateStride);
                u8 *insn = com_code + gate * GateStride;
                encode(insn, 8, arm ? 0xd61f020058000050ul : 0xcccc0000000225fful);
                encode(insn + 8, 8, COM_GATE + gate * GateStride);
                ++next;
            }
            if (first == next)
                fail("missing COM vtable", kind);
        }
        ++com_pages;
    }
}
static int com_supports(unsigned kind, u64 riid) {
    u64 first = load(riid, 8), last = load(riid + 8, 8);
    if (kind == AdsUserKind || kind == AdsGroupKind) {
        if (first == 0x11cefd15fd8256d0ul && last == 0x53759e8c6002c4abul) // IID_IADs
            return 1;
        if (first == 0x11cf410f27636b00ul && last == 0x53759e8c6002ffb1ul)
            return kind == AdsGroupKind;
        if (first == 0x20400 && last == 0x46000000000000c0ul) // IID_IDispatch
            return 1;
    }
    if (kind == MemoryStreamKind && first == 0x11ce2a1c0c733a30ul && last == 0x3d774400aa00e5adul)
        return 1; // IID_ISequentialStream
    if (last != 0x46000000000000c0ul)
        return 0;
    if (!first) // IID_IUnknown
        return 1;
    if (kind == MemoryStreamKind)
        return first == 12; // IID_IStream
    if (kind == DesktopFactoryKind || kind == LinkFactoryKind)
        return first == 1;                          // IID_IClassFactory
    return kind == DesktopKind && first == 0x214e6; // IID_IShellFolder
}
static u64 com_address(const ComObject *o) {
    return COM_OBJECTS + 8 * (o - com_objects);
}
static ComObject *com_allocate(unsigned kind) {
    for (unsigned i = 0; i < ComObjectCount; i++) {
        unsigned k = next_com_object++ % ComObjectCount;
        ComObject *o = com_objects + k;
        if (o->refs)
            continue;
        com_publish(kind);
        *o = (ComObject){1, kind, running, 0};
        encode(com_data + ComObjectStart + 8 * k, 8, com_tables[kind]);
        return o;
    }
    return 0;
}
static void com_forget(ComObject *o) {
    encode(com_data + ComObjectStart + 8 * (o - com_objects), 8, 0);
    *o = (ComObject){0};
}
static u32 com_offer(unsigned kind, u64 riid, u64 output) {
    if (!output)
        return ComPointer;
    save(output, 8, 0);
    if (kind >= ComKinds || (riid && !com_supports(kind, riid)))
        return ComNoInterface;
    ComObject *o = com_allocate(kind);
    if (!o)
        return ComNoMemory;
    save(output, 8, com_address(o));
    return 0;
}
static u32 link_create(u64 iid, u64 out);
static u32 link_method(ComObject *o, unsigned slot, const u64 *a);
static u32 shell_com_create(int link, u64 outer, u64 iid, u64 out) {
    if (!iid || !out)
        return ComPointer;
    save(out, 8, 0);
    if (outer)
        return ComNoAggregation;
    return link ? link_create(iid, out) : com_offer(DesktopKind, iid, out);
}
static u32 shell_activation(int create, int link, const u64 *a) {
    return create ? shell_com_create(link, a[1], a[3], a[4])
                  : com_offer(link ? LinkFactoryKind : DesktopFactoryKind, a[3], a[4]);
}
static u32 shell_factory(int link, unsigned slot, const u64 *a) {
    static unsigned locks[2];
    if (slot == 3)
        return shell_com_create(link, a[1], a[2], a[3]);
    if (slot != 4)
        return ComNotImplemented;
    // This built-in server remains resident. Balance explicit locks across
    // factory lifetimes and reject unmatched releases.
    if ((u32)a[1]) {
        if (locks[link] == ~0u)
            return ComNoMemory;
        locks[link]++;
    } else {
        if (!locks[link])
            return 0x8000ffffu;
        locks[link]--;
    }
    return 0;
}
static u32 desktop_method(unsigned slot, const u64 *a);
static u32 ads_method(const ComObject *o, unsigned slot, const u64 *a);
static u32 memory_stream_call(ComObject *, unsigned, const u64 *);
static void memory_stream_close(ComObject *);
static u32 rt_method(ComObject *o, unsigned slot, const u64 *a);
static u32 com_dispatch(unsigned method, const u64 *a) {
    u64 off = a[0] - COM_OBJECTS;
    unsigned kind = method / ComSlotCount, slot = method % ComSlotCount;
    if (!com_pages || (off & 7) || off >= ComObjectCount * 8u)
        return ComPointer;
    ComObject *o = com_objects + off / 8;
    if (!o->refs || o->kind != kind)
        return ComPointer;
    // These WinRT objects and factories are agile within one worker.
    // Shell and directory objects remain bound to their original thread.
    if (kind >= ActivationFactoryKind && kind < ComKinds)
        return rt_method(o, slot, a);
    if (kind != MemoryStreamKind && o->owner != running)
        return ComSameThread;
    if (kind == ShellLinkWideKind || kind == ShellLinkAnsiKind || kind == PersistStreamKind ||
        kind == PersistFileKind)
        return link_method(o, slot, a);
    if (!slot) {
        if (!a[1] || !a[2])
            return ComPointer;
        save(a[2], 8, 0);
        if (!com_supports(kind, a[1]))
            return ComNoInterface;
        if (o->refs == ~0u)
            return ComNoMemory;
        o->refs++;
        save(a[2], 8, a[0]);
        return 0;
    }
    if (slot == 1) {
        if (o->refs == ~0u)
            fail("COM reference limit", a[0]);
        return ++o->refs;
    }
    if (slot == 2) {
        if (!--o->refs) {
            if (kind == MemoryStreamKind)
                memory_stream_close(o);
            com_forget(o);
        }
        return o->refs;
    }
    if (kind == MemoryStreamKind)
        return memory_stream_call(o, slot, a);
    if (kind == DesktopFactoryKind || kind == LinkFactoryKind)
        return shell_factory(kind == LinkFactoryKind, slot, a);
    if (kind == DesktopKind)
        return desktop_method(slot, a);
    if (kind == AdsUserKind || kind == AdsGroupKind)
        return ads_method(o, slot, a);
    return ComNotImplemented;
}
