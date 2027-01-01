// The broker derives owner from the requesting pipe. Neither handles nor
// names are Linux descriptors or paths. No guest memory is accessed here.
#include "imagecount.h"
#include "volumesize.h"
static unsigned volume_capacity = BaseVolume;
// Some NTFS data volumes omit the DOS name record. This setting belongs
// to the virtual volume and is inherited by every process in the session.
static int long_names_only;
enum {
    // Only an authorized synchronous MSI program can use the last
    // channel. The public launch and desktop limits remain unchanged.
    Clients = ClientLimit + 1,
    FileCount = 16,      // ordinary volumes and bounded MSI database arrays
    PackageEntries = 22, // scoped volumes with an explicit package area
    FileBytes = 4096,    // inline wire capacity
    DeployAbsent = 0xfffd,
    DeployArchive = 0xfffe,
    DeployInline = 0xffff, // an impossible UTF-16 byte length
    SectorBytes = 512,
    SectorsPerCluster = 8,
    ClusterBytes = SectorBytes * SectorsPerCluster,
    VolumeBytes = BaseVolume, // upper bound of a single transfer
    NameUnits = 64,
    SharedServices = 5,
    ScCatalogSlot = SharedServices + 2,
    ScWatchLimit = ScCatalogSlot + 1,
    ScNoticeBytes = 2 * (NameUnits - 1),
    ScCreated = 0x80,
    ScDeleted = 0x100,
    ScStateMask = 0x7f,
    ScDeletePending = 0x200,
    ScWaitReady = 0x73636e74,
    TimerWaitReady = 0x746d6170,
    PoolWaitSlots = 16,
    PoolWaitReady = 0x70776169,
    PoolTimerReady = 0x7074696d,
    TimerReplaceOnly = 1u << 8,
    ScEnumLimit = SharedServices + 1, // shared host and stored service
    ScEnumBytes = 40 + 4 * NameUnits,
    ScCommentBytes = 127 * 2,
    CatalogField = NameUnits * 2,
    ShareBytes = CatalogField * 3,
    DirectorySlots = 8,
    DirectoryRowBytes = CatalogField * 3 + 16,
    DirectoryBytes = DirectoryRowBytes * DirectorySlots,
    OpenCount = 64,
    FirstFile = 16,
    SyncCount = 32,
    ThreadLimit = 8,
    WaitLimit = 64,
    Input = 1,
    Output,
    ErrorOutput,
    Diagnostic,
    Timestamp,
    FileTimeNow,
    WaitBatch,
    Launch,
    CommandLine,
    ProcessInfo,
    ProcessFinished,
    ReadImage,
    DeviceReady,
    NextIrp,
    CompleteIrp,
    DriverDone,
    DeviceControl,
    NativeDevice,
    NativeDeviceOpen,
    ScManager,
    ScCreate,
    ScOpen,
    ScClose,
    ScDelete,
    ScQuery,
    ScStart,
    ScControl,
    ScName,
    ScDispatch,
    ScRegister,
    ScReport,
    ScAcknowledge,
    OpenDisk,
    NewPipe,
    ListenPipe,
    DisconnectPipe,
    AwaitPipe,
    PipeInfo,
    PipeMode,
    PipePeek,
    PipeState,
    AnonymousPipe,
    PipePeer,
    HandleAttributes,
    CopyHandle,
    CloseObject,
    ReadDisk,
    WriteDisk,
    FlushDisk,
    ReadAtDisk,
    WriteAtDisk,
    ReadLarge,
    WriteLarge,
    CommitDisk,
    SeekDisk,
    SizeDisk,
    EndDisk,
    ResizeDisk,
    AllocateDisk,
    DescribeDisk,
    CursorDisk,
    TypeDisk,
    AttributesDisk,
    DeleteDisk,
    MoveDisk,
    CopyDisk,
    CreateFolder,
    RemoveFolder,
    ChangeFolder,
    ReadAttributes,
    ScanFolder,
    ReadTimes,
    SetTimes,
    FileDetails,
    ChangeDetails,
    MarkDeletion,
    SetDiskAttributes,
    QueryDirectory,
    PathDetails,
    RenameDisk,
    UnlinkDisk,
    VolumeInfo,
    OpenEvent,
    OpenMutex,
    OpenSemaphore,
    FindEvent,
    FindMutex,
    FindSemaphore,
    Signal,
    Reset,
    UnlockMutex,
    PostSemaphore,
    RetireThread,
    BeginWait,
    SignalWait,
    CancelObjectWait,
    CreatePort,
    PostPort,
    ReadPort,
    InterruptPort,
    SetPortModes,
    QueuePipeRead,
    QueuePipeWrite,
    QueuePipeConnect,
    QueueDirectory,
    CancelRequests,
    CollectRequest,
    PollRequests,
    ArmChange,
    RepeatChange,
    CreateSection,
    FindSection,
    MapSection,
    UnmapSection,
    FlushSection,
    AcquireView,
    FinishView,
    ClipOpen,
    ClipClose,
    ClipEmpty,
    ClipPut,
    ClipRead,
    ClipAvailable,
    ClipSequence,
    ClipWindowGone,
    ClipDelivered,
    CreateKey,
    OpenKey,
    CreateRelativeKey,
    OpenRelativeKey,
    DeleteOpenKey,
    ReadValueInfo,
    IndexValue,
    ReadKeyInfo,
    IndexKey,
    DeleteKey,
    CloseKey,
    SetValue,
    QueryValue,
    DeleteValue,
    WatchKey,
    FlushKey,
    PublishWindow,
    RetireWindow,
    SuspendOwner,
    RestoreOwner,
    SearchWindow,
    IdentifyWindow,
    InspectPopup,
    ReadGuiThread,
    PublishFocus,
    PublishEncoding,
    PromotePopup,
    MovePopup,
    SavePlacement,
    RelatedPopup,
    HitPopup,
    ReadCaption,
    RenameWindow,
    SetWindowMenu,
    SetWindowBar,
    SetMenuPanel,
    SendWindow,
    PostWindow,
    ReceiveWindow,
    AnswerWindow,
    PointerState,
    Rectangle,
    RenderList,
    BlitRead,
    BlitWrite,
    BlitWithin,
    AddUpdate,
    SubtractUpdate,
    StartClip,
    StopClip,
    PaintText,
    MeasureText,
    Pixel,
    Present,
    NetSocket,
    NetCleanup,
    NetBind,
    NetConnect,
    NetListen,
    NetAccept,
    NetShutdown,
    NetLocal,
    NetPeer,
    NetGetOption,
    NetSetOption,
    NetIoctl,
    NetSend,
    NetReceive,
    NetClose,
    ResolveDns,
    NetworkQuery,
    NetworkReceive,
    NetworkComplete,
    DeployFiles,
    ReadMedia,
    ReadPackage,
    PrepareArchive,
    StageArchive,
    CommitArchive,
    Key,
    // Keep existing IPC operation numbers stable in quota diagnostics.
    ScConfig,
    QueryProduct,
    SealActionMedia,
    SessionAtom,
    PublishThread,
    CaptureTasks,
    ReadTasks,
    SecurityPolicy,
    ListWindows,
    ShareCatalog,
    IdentityCatalog,
    FileProtection,
    OpenTimer,
    FindTimer,
    ArmTimer,
    StopTimer,
    QueueNetRead,
    QueueNetWrite,
    NetSelectEvent,
    NetEnumEvents,
    NetCloseEvent,
    DigestDisk,
    CacheArchive,
    NewWaitPacket,
    BindWaitPacket,
    CancelWaitPacket,
    QueryWaitPacket,
    NextInstallSlice,
    ReadCodePage,
    RunInstallProgram,
    NextProgramSlice,
    ChangeByteRange,
    QueueRangeLock,
    ClipFormatName,
    ClipWindows,
    ClipFormats,
    ClipNext,
    ClipListen,
    ScLookup,
    ScEnumerate,
    LogOpen,
    LogClose,
    LogInfo,
    LogReport,
    LogRead,
    LogWatch,
    Pulse,
    ScWatch,
    ScUnwatch,
    ScReceive,
    TimerReceive,
    PoolWatchBind,
    PoolWatchTake,
    PoolDeadline,
    PoolWatchDrop,
    PoolCheckEvent,
    TrayRequest,
    RemoveApplication,
    QueryInterfaceClass,
    PublishInterfaceFields,
    QueryNodeFields,
    PublishNodeFields,
    QueryPidSession,
    QueryConnection,
    WatchSession,
    ReadNetTotals,
    ReadUdpState,
    UpdateCaret,
    ReadImageFrame,
    ProductFeatureUse,
    ReplaceDisk,
    StartCopyDisk,
    StepCopyDisk,
    LastRequest = StepCopyDisk,
    Chunk = 256
};
enum {
    InteractiveSessionId = 1,
    ChildBase = 0x20000000,
    ChildSpan = 0x04000000,
    CaretBytes = 16,
    CaretShown = 1,
    CaretGray = 2,
    WindowLabelBytes = 126,
    WindowPayload = 1024,
    WindowNotice = 0x10000,
    LostForeground = 0x10002,
    GainedForeground = 0x10003,
    ViewerCommand = 0x10004,
    CopyWindowData = 0x4a
};
typedef struct {
    u32 op, n;
    u64 value;
    u32 a, b, c, error;
    union {
        u32 inherit;          // Open operations
        u32 wait_ms;          // Relative timeout for a retained Win32 wait
        u32 seek_format;      // SeekDisk signedness and result width
        u32 view;             // Display operations, zero for the root window
        u32 offset_high;      // NativeDevice read or write
        u32 requestor;        // NextIrp reply
        u32 service_bytes;    // Installer metadata after the file records
        u32 port_file;        // File handle for port association
        u32 completion_event; // Transfer, issuing client's handle table
    };
    union {
        u32 notices;      // Replies only, set by respond() before every delivery
        u32 device_event; // NativeDevice request, independent of offset_high
    };
    u8 data[FileBytes];
    u64 io_context; // Optional 8-byte field, positioned or pipe I/O with a context.
} Message;
enum { SeekExtended, SeekLowOnly, SeekHighLow, SeekSignedLong };
// Position validation and cursor replacement are one broker operation.
// In particular a failed low-only seek must leave all duplicates unchanged.
static u32 seek_position(Message *m, u64 base, u64 *position) {
    if (m->seek_format > SeekSignedLong)
        return 87;
    u64 shift = ((u64)m->b << 32) | m->a;
    if ((m->c || m->seek_format != SeekExtended) && (shift >> 63) && 0ul - shift > base)
        return 131;
    u64 result = base + shift;
    if ((result >> 63) || (m->seek_format == SeekLowOnly && result > 0xffffffffu))
        return 87;
    // The CRT's 32-bit _lseek cannot represent a new positive
    // position past LONG_MAX. Check before publishing a shared cursor.
    if (m->seek_format == SeekSignedLong && result > 0x7fffffffu)
        return 534;
    *position = result;
    return 0;
}
#include "atomtable.h"
#pragma clang section bss = "ib_station"
#include "clipboard.h"
#pragma clang section bss = ""
typedef struct {
    u16 ch[NameUnits];
} Name;
// A detached stream is reachable only through outstanding handles. Ordinary
// pending deletion still reserves the name until the last close.
enum { DeleteOnClose = 1, DeleteByHandle, DetachedStream };
enum { FileAclBytes = 1024 };
typedef struct {
    u16 control, size;
    u8 data[FileAclBytes];
} FileAcl;
typedef struct {
    Name name;
    u8 *bytes;
    u32 length, pending, image_owners, revision, directory, nonresident;
    // The last open handle releases explicit reservations and any
    // speculative growth observed by file information queries.
    u32 reservation, growth;
    // A POSIX disposition belongs to the file object, not to a numeric
    // handle. A one-based cursor slot survives table compaction.
    u32 unlink_cursor;
    // Immutable package byte offset plus one. No pointer into the mutable pool.
    u32 archive;
    u64 created, accessed, written, changed, identity;
    u32 attributes;
    FileAcl acl;
} MemoryFile;
static u32 (*read_archive)(const MemoryFile *, unsigned, u8 *, unsigned);
typedef struct {
    Name name;
    unsigned refs, kind, manual, signaled, maximum;
    unsigned holder, depth, abandoned;
    u64 due, period;
    struct WaitPacket *waiting;
    struct PoolWatch *watches;
} SyncObject;
#include "viewlayout.h"
typedef struct {
    Name name;
    u32 size, protection, refs, handles, revision;
    MemoryFile *file;
    u8 *bytes;
} Section;
typedef struct {
    unsigned done;
    u32 status;
} Completion;
typedef struct {
    Name pattern, after;
} DirectoryCursor;
typedef struct {
    u64 offset;
    unsigned refs, overlapped, completed, modes;
    struct IoPort *port;
    u64 port_key;
    u32 port_id;
    // Shared by duplicated handles. A separate open learns its own
    // sequence of extending writes, even on the same data stream.
    u32 extensions;
    // Remember successful data transfers on this open. A second
    // CreateFile has independent completion and cursor state.
    u32 cached_io, delete_on_close;
    DirectoryCursor scan;
} FileCursor;
enum { ListProcesses = 2, ListThreads = 4 };
typedef struct {
    u8 kinds, process, thread, masks[Clients];
} TaskCursor;
typedef struct {
    MemoryFile *file;
    FileCursor *cursor;
    SyncObject *sync;
    Section *section;
    Completion *completion;
    struct IoPort *port;
    struct WaitPacket *packet;
    struct NamedPipe *pipe;
    u32 rights, share, granted;
    u32 side, flags;
    TaskCursor tasks;
    u8 security;
} Handle;
enum { HandleToken = 1, HandlePolicy = 2 };
static unsigned archive_capacity;
static unsigned entry_limit(void) {
    return archive_capacity ? PackageEntries : FileCount;
}
#pragma clang section bss = "ib_station"
static MemoryFile files[PackageEntries];
#pragma clang section bss = ""
static MemoryFile volume_root_file = {.directory = 1, .identity = ~0ul};
static Name working[Clients];
static u64 disk_now;
static u64 volume_serial, last_file_index;
enum { ReadMetadata = 128, WriteMetadata = 256, DetailsName = 72 };
static int state_dirty;
static unsigned file_count, opens[Clients];
#ifdef IB_SESSION_IN_BROKER
static Handle (*handles)[OpenCount];
#else
static Handle handles[Clients][OpenCount];
#endif
#pragma clang section bss = "ib_station"
static SyncObject objects[SyncCount];
#pragma clang section bss = ""
static unsigned guest_pid(unsigned index) {
    return (index + 1) * 4;
}
static unsigned guest_tid(unsigned pid, unsigned thread) {
    return pid * 1024 + 4 + 4 * thread;
}

static int same_name(const Name *a, const Name *b) {
    for (unsigned i = 0; i < NameUnits; i++) {
        if (a->ch[i] != b->ch[i])
            return 0;
        if (!a->ch[i])
            return 1;
    }
    return 0;
}
static unsigned fold_ascii_name(unsigned c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static int name_equal_folded(const Name *x, const Name *y) {
    for (unsigned i = 0; i < NameUnits; i++) {
        if (fold_ascii_name(x->ch[i]) != fold_ascii_name(y->ch[i]))
            return 0;
        if (!x->ch[i])
            return 1;
    }
    return 0;
}
#include "handleid.h"
#include "registry.h"
#include "paths.h"
#include "machinepath.h"
// Deliberately limited BMP repertoire for path-like and device names.
static int parse_units(Name *name, const u8 *data, unsigned bytes, int disk) {
    if (!bytes || bytes >= 2 * NameUnits || bytes % 2)
        return 0;
    unsigned n = bytes / 2;
    for (unsigned i = 0; i < n; i++) {
        u16 c = data[i * 2] + 256u * data[2 * i + 1];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '_' || c == '-' || c == '.' || (c >= 0x3041 && c <= 0x3096) ||
              (c >= 0x30a1 && c <= 0x30fe) || (c >= 0x4e00 && c <= 0x9fff)))
            return 0;
        name->ch[i] = (disk && c >= 'A' && c <= 'Z') ? c + 32 : c;
    }
    name->ch[n] = 0;
    if (!disk)
        return 1;
    if (name->ch[n - 1] == '.')
        return 0;
    unsigned stem = 0;
    while (stem < n && name->ch[stem] != '.')
        stem++;
    if (stem == 3 || (stem == 4 && name->ch[3] >= '1' && name->ch[3] <= '9')) {
        const char *reserved[] = {"con", "prn", "aux", "nul", "com", "lpt"};
        for (unsigned j = stem == 3 ? 0 : 4; j < (stem == 3 ? 4 : 6); j++) {
            if (name->ch[0] == reserved[j][0] && name->ch[1] == reserved[j][1] &&
                name->ch[2] == reserved[j][2])
                return 0;
        }
    }
    return 1;
}
static int parse_name(Name *name, const Message *msg, int disk) {
    return parse_units(name, msg->data, msg->n, disk);
}
#include "handles.h"
#include "porttypes.h"
#include "byteranges.h"
#include "diropen.h"
#include "allocation.h"
#include "contents.h"
#include "pipes.h"
#include "directorywatch.h"
// All duplicates share one file object (cursor). Independent opens
// remain usable after its last handle closes, but cannot admit new opens.
enum { RetireOnClose = 1, UnlinkOnClose };
static unsigned deleting_cursors;
static int delete_armed(const MemoryFile *f) {
    if (deleting_cursors)
        for (unsigned p = 0; p < Clients; ++p)
            for (unsigned i = 0; i < opens[p]; ++i) {
                const Handle *h = &handles[p][i];
                if (h->file == f && h->cursor && h->cursor->delete_on_close)
                    return 1;
            }
    return 0;
}
#include "sections.h"
#include "principal.h"
#include "disk.h"
enum { Inheritable = 1, ProtectClose = 2 };
enum { CopyRights = 1, CopyAndClose = 2 };
static void port_retire(unsigned owner, unsigned slot);
static void pending_retire(unsigned owner, unsigned slot);
static void cancel_endpoint(FileCursor *end);
static void release_port(struct IoPort *p);
enum { CanChange = 2 };
static void queue_wait_packets(SyncObject *o);
static void signal_pool_watches(SyncObject *o);
static void signal_wait_target(SyncObject *o) {
    o->signaled = 1;
    if (o->waiting)
        queue_wait_packets(o);
    if (o->watches && o->signaled)
        signal_pool_watches(o);
}
#include "loopback.h"
#include "sync.h"
#include "keywatch.h"
#include "completion.h"
#include "waitpacket.h"
#include "pipepending.h"
static void release(Handle *o) {
    MemoryFile *file = o->file;
    if (o->cursor && o->cursor->refs == 1 && (o->pipe || (file && file->directory))) {
        if (pipe_store)
            cancel_endpoint(o->cursor);
        watch_end(o->cursor);
    }
    if (o->pipe) {
        pipe_close(o);
    }
    if (o->sync && !--o->sync->refs && o->sync->kind == OpenTimer)
        disarm_waitable(o->sync);
    if (o->section) {
        if (!--o->section->handles)
            o->section->name.ch[0] = 0;
        drop_section(o->section);
    }
    if (o->packet && !--o->packet->refs)
        cancel_wait_packet(o->packet, 1);
    if (o->port)
        release_port(o->port);
    if (file && !file->directory && o->cursor) {
        if (pipe_store)
            cancel_range_waiters(o);
        if (used_ranges)
            range_close(o);
    }
    if (o->cursor && !--o->cursor->refs) {
        if (o->cursor->port)
            release_port(o->cursor->port);
        if (file && file->pending == DeleteByHandle && file->unlink_cursor &&
            o->cursor == positions + file->unlink_cursor - 1)
            unlink_open_stream(file);
        if (file && o->cursor->delete_on_close) {
            deleting_cursors--;
            if (file->pending != DetachedStream && !file->unlink_cursor) {
                if (o->cursor->delete_on_close == UnlinkOnClose)
                    unlink_open_stream(file);
                else
                    file->pending = DeleteOnClose;
            }
            state_dirty = 1;
        }
    }
    *o = (Handle){0};
    if (file && (file->reservation || file->growth) && !open_file_handles(file))
        file->reservation = file->growth = 0;
    if (file && file->pending && !disk_open(file))
        remove_disk(file);
}
// Live progress notifications use normal tagged file handles. A callback
// can trigger compaction of the file table, so never retain file pointers.
enum { CopyDepth = 8, CopyNext = 1, CopyCancel, CopyStop, CopyFinish };
typedef struct {
    u32 source, target, total, done, read_revision, write_revision;
    u32 keep_acl;
} CopyTrack;
#pragma clang section bss = "ib_station"
static CopyTrack copy_tracks[Clients][CopyDepth];
#pragma clang section bss = ""
static void release_all(unsigned owner) {
    memset(copy_tracks[owner], 0, sizeof copy_tracks[owner]);
    clear_pool_watches(owner);
    working[owner] = (Name){0};
    for (unsigned i = 0; i < file_count; i++)
        files[i].image_owners &= ~(1u << owner);
    registry_release(owner);
    clip_release(owner);
    close_views(owner);
    for (unsigned i = 0; i < ThreadLimit; i++)
        retire_thread(owner, i);
    if (pipe_store) {
        pipe_store->ready[owner] = 0;
        pipe_store->anonymous[owner] = (PipeDirectory){0};
    }
    for (unsigned i = 0; i < opens[owner]; i++)
        release(&handles[owner][i]);
}
static u32 open_disk(Handle *o, Name *name, Message *msg, FileCursor *cursor, unsigned initial,
                     unsigned zeros) {
    // Only data read/write and DELETE participate in file sharing.
    u32 rights = (msg->a & 3) | ((msg->a & 0x10000) ? 4 : 0), share = msg->b, mode = msg->c & 7;
    unsigned required = msg->c & RequireDirectory;
    int retire = !!(msg->c & OpenDeleteOnClose);
    if ((msg->c & ~(7 | AcceptDirectory | RequireDirectory | NativeOpen | OverlappedOpen |
                    CreationAttributes | CreateWithData | OpenDeleteOnClose)) ||
        ((msg->c & CreationAttributes) && (msg->c & (NativeOpen | RequireDirectory))) ||
        (required && !(msg->c & AcceptDirectory)))
        return 87;
    if ((msg->a & ~0x17019fu) || (msg->a & 6) == 4 || share > 7 || mode < 1 || mode > 5)
        return 87;
    if (retire && (!(rights & 4) || (msg->c & (CreateReadOnly | RequireDirectory))))
        return 87;
    if ((mode == 2 || mode == 5) && !(rights & 2))
        return 5;
    if (!disk_parent_exists(name))
        return 3;
    MemoryFile *f = name->ch[0] ? find_disk(name) : &volume_root_file;
    int exists = !!f;
    if (!exists && (mode == 3 || mode == 5))
        return 2;
    if (!exists) {
        if (file_count >= entry_limit() || last_file_index >= ~1ul)
            return 112;
        f = &files[file_count];
    } else {
        if (f->pending)
            return msg->c & NativeOpen ? DeletePending : 5;
        if (retire && (f->directory || f->attributes & 1))
            return msg->c & NativeOpen ? CannotDelete : 5;
        if (retire && mapped_file(f, 0))
            return 32;
        if (f->directory && !(msg->c & AcceptDirectory))
            return msg->c & NativeOpen ? FileIsDirectory : 5;
        if (!f->directory && required)
            return 267;
    }
    if (((exists && f->directory) || required) && (mode == 2 || mode == 5))
        return 5;
    if (!exists && required && !(msg->c & NativeOpen))
        return 3;
    if (exists && !file_permits(f, msg->a))
        return 5;
    if (exists && f->archive && (msg->a & (6 | WriteMetadata | 0x10000 | 0x10)))
        return 5;
    if (exists && f->image_owners && (rights & 6))
        return 32;
    if (exists && mode == 1)
        return 80;
    if (exists && (f->attributes & 1) && (rights & 2))
        return 5;
    if (exists && !(share & 2) && mapped_file(f, 1))
        return 32;
    // Both directions must pass before any side effect, including truncation.
    for (unsigned p = 0; p < Clients; p++)
        for (unsigned j = 0; j < opens[p]; j++) {
            Handle *other = &handles[p][j];
            if (other->file == f && ((rights & ~other->share) || (other->rights & ~share)))
                return 32;
        }
    // Only a broker-owned progress copy supplies a zero-filled extent.
    // The inline payload and the new file position stay independent of it.
    if (zeros && (initial || mode != 2))
        return 87;
    unsigned size = initial ? initial : zeros;
    // Check the volume budget before issuing an identity or truncating.
    if (size) {
        unsigned committed = committed_except(exists ? f : 0);
        if (committed > volume_capacity || size > volume_capacity - committed)
            return 112;
    }
    if (!exists) {
        if (!parent_permits(name, !!required))
            return 5;
        memset(f, 0, sizeof *f);
        u32 inherit_error = inherit_acl(&f->acl, name, !!required, 0);
        if (inherit_error)
            return inherit_error;
        if (!acl_room(0, f->acl.size))
            return 112;
        f->directory = !!required;
        // Creation attributes do not revoke the requested access of the
        // creating handle. Subsequent opens see the read-only bit.
        if (msg->c & CreationAttributes)
            f->attributes = 32 | !!(msg->c & CreateReadOnly) | (msg->c & CreateHidden ? 2 : 0) |
                            (msg->c & CreateSystem ? 4 : 0);
        f->name = *name;
        f->identity = ++last_file_index;
        f->created = f->written = f->accessed = f->changed = disk_now;
        file_count++;
        state_dirty = 1;
        watch_name(f, ActionAdded);
    }
    if (mode == 2 || mode == 5) {
        if (mapped_file(f, 0))
            return 1224;
        unsigned previous = f->length;
        if (!resize_contents(f, size))
            return 112;
        f->reservation = f->growth = 0;
        // resize_contents clears the extension. A replacement must
        // also clear every byte retained from the previous file.
        if (zeros && previous)
            memset(f->bytes, 0, previous < zeros ? previous : zeros);
        if (initial) {
            memcpy(f->bytes, msg->data + msg->n - initial, initial);
            f->accessed = disk_now;
        }
        f->written = f->changed = disk_now;
        if (previous || size) {
            f->revision++;
            watch_modified(f, WatchWrite | (previous != size ? WatchSize : 0) |
                                  (initial ? WatchAccess : 0));
        }
        state_dirty = 1;
    }
    msg->error = 0;
    if (mode == 2 || mode == 4)
        msg->error = exists ? 183 : 0;
    o->file = f;
    o->rights = rights;
    o->granted = msg->a;
    o->share = share;
    // Windows 11's first wait also succeeds for a newly created
    // overlapped file. Later requests can reset this shared signal.
    if (retire) {
        deleting_cursors++;
        state_dirty = 1;
    }
    *cursor = (FileCursor){.refs = 1,
                           .delete_on_close = retire ? RetireOnClose : 0,
                           .offset = initial,
                           .cached_io = !!initial,
                           .overlapped = !!(msg->c & OverlappedOpen),
                           .completed = !f->directory};
    o->cursor = cursor;
    return 0;
}
#include "diskcopy.h"
// Win32 events, mutexes, semaphores and sections share a session-local,
// case-sensitive namespace. These names never enter a path parser. The
// worker has already interpreted Local\\; validate each component again.
static int parse_sync_name(Name *name, const Message *msg) {
    if (!msg->n || (msg->n & 1) || msg->n >= 2 * NameUnits)
        return 0;
    unsigned n = msg->n / 2;
    int pair = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned c = decode(msg->data + 2 * i, 2);
        if (c < 0x20 || c == '\\' || c == '/' || pair != (c >= 0xdc00 && c <= 0xdfff))
            return 0;
        pair = c >= 0xd800 && c < 0xdc00;
        name->ch[i] = c;
    }
    name->ch[n] = 0;
    return !pair;
}
// The name remains a counted disk name. A nonempty suffix is opaque
// file content. This operation has no relative, UNC or device form.
static u32 initial_data(const Message *msg, Name *name, unsigned *bytes) {
    if (msg->c != (CreateWithData | 2) || msg->n < 5 || msg->n > FileBytes || msg->inherit ||
        msg->a != InitialAccess || msg->b)
        return 87;
    unsigned n = decode(msg->data, 2);
    if (n >= msg->n - 2 || !disk_name(name, msg->data + 2, n, 0))
        return 123;
    *bytes = msg->n - 2 - n;
    return 0;
}
static void object_open(unsigned owner, Message *msg) {
    Name name = {0};
    int disk = msg->op == OpenDisk;
    unsigned index = free_slot(owner, OpenCount);
    u64 backing = msg->value;
    msg->value = disk ? ~0ul : 0;
    u32 err = 0;
    unsigned initial = 0;
    if (disk && (msg->c & CreateWithData))
        err = backing ? 87 : initial_data(msg, &name, &initial);
    else if (msg->inherit > 1)
        err = 87;
    else if (disk ? ((msg->n || !(msg->c & AcceptDirectory)) &&
                     !disk_name(&name, msg->data, msg->n, 0))
                  : (msg->n && !parse_sync_name(&name, msg)))
        err = 123;
    if (!err && index == OpenCount)
        err = 4;
    if (!err) {
        Handle *o = &handles[owner][index];
        if (disk) {
            FileCursor *cursor = free_cursor();
            err = cursor ? relative_file(owner, &name, backing) : 4;
            if (!err)
                err = open_disk(o, &name, msg, cursor, initial, 0);
        } else if (msg->op == CreateSection || msg->op == FindSection)
            err = open_section(owner, o, &name, msg, backing);
        else if (find_section(&name))
            err = 6;
        else
            err = open_sync(owner, o, &name, msg, backing);
        if (!err)
            o->flags = msg->inherit;
    }
    if (err)
        msg->error = err;
    else
        msg->value = issue_handle(owner, index);
    msg->n = 0;
}
static void disk_io(unsigned owner, Handle *o, Message *msg) {
    int reading = msg->op == ReadDisk || msg->op == ReadAtDisk || msg->op == ReadLarge;
    int large = long_transfer(msg->op);
    u8 *buffer = large ? transfer_bytes : msg->data;
    u32 n = msg->n;
    msg->n = msg->value = 0;
    if (n > (large ? VolumeBytes : FileBytes)) {
        msg->error = 87;
        return;
    }
    if (!o || !o->file) {
        msg->error = 6;
        return;
    }
    if (o->file->directory) {
        msg->error = 1;
        return;
    }
    if (!(o->rights & (reading ? 1 : 2))) {
        msg->error = 5;
        return;
    }
    if (o->cursor->overlapped && (msg->op == ReadDisk || msg->op == WriteDisk || !msg->c)) {
        msg->error = 87;
        return;
    }
    MemoryFile *f = o->file;
    u64 pos = o->cursor->offset;
    // Resolve both explicit and end-relative offsets in this request.
    // A duplicate handle or inherited cursor must not observe a separate seek.
    if (msg->op == ReadAtDisk || msg->op == WriteAtDisk || large) {
        if (msg->c == 1)
            pos = ((u64)msg->b << 32) | msg->a;
        else if (msg->c == 2 && !reading)
            pos = f->length;
        else if (msg->c) {
            msg->error = 87;
            return;
        }
        if (pos >> 63) {
            msg->error = 87;
            return;
        }
    }
    if (used_ranges && !range_permits(owner, o, pos, n, !reading)) {
        if (!o->cursor->overlapped) {
            // The seek precedes the attempted transfer. No bytes move.
            // Windows 11 reports a completed operation for both directions.
            o->cursor->offset = pos;
            o->cursor->completed = 1;
            msg->c = DiskSyncConflict;
        }
        msg->error = 33;
        return;
    }
    // Zero-length probes do not extend the stream or initialize the
    // cache, but do follow the cached completion path on a used open.
    int cached = o->cursor->cached_io && (reading || !n || pos + n <= f->length);
    int seek_read = reading && n && !cached && msg->c == 1 && msg->op != ReadDisk;
    if (reading) {
        unsigned remaining = pos < f->length ? f->length - pos : 0;
        if (n > remaining)
            n = remaining;
        if (n && f->archive) {
            u32 error = read_archive ? read_archive(f, pos, buffer, n) : 5;
            if (error) {
                msg->error = error;
                return;
            }
        } else if (n)
            memcpy(buffer, f->bytes + pos, n);
    } else if (n) {
        if (f->archive) {
            msg->error = 5;
            return;
        }
        unsigned before = f->length;
        int external = f->nonresident;
        unsigned previous_allocation = pos + n > before ? stream_allocation(f, &f->name) : 0;
        if (pos > volume_capacity || n > volume_capacity - pos ||
            (pos + n > f->length && !resize_contents(f, pos + n))) {
            msg->error = 112;
            return;
        }
        // Moving existing resident bytes into the first cluster consumes
        // that cluster. A write beyond it also extends the new stream.
        if (!external && before && f->nonresident)
            previous_allocation = ClusterBytes;
        if (f->nonresident && f->length > before && f->length > previous_allocation)
            record_growth(f, o->cursor, previous_allocation);
        memcpy(f->bytes + pos, buffer, n);
        f->revision++;
        f->accessed = f->written = f->changed = disk_now;
        state_dirty = 1;
        watch_modified(f, WatchWrite | WatchAccess | (f->length != before ? WatchSize : 0));
    }
    if ((n || seek_read) && !o->cursor->overlapped)
        o->cursor->offset = pos + n;
    if (n && !f->archive && !o->cursor->overlapped)
        o->cursor->cached_io = 1;
    if (cached) {
        // A cached transfer preserves the file object's previous signal.
        // disk_request still signals the supplied event independently.
        if (msg->op != ReadDisk && msg->op != WriteDisk)
            msg->c = DiskCached;
    } else {
        // An asynchronous open with an explicit event signals only the event.
        o->cursor->completed = !(o->cursor->modes & FileSkipSignal) &&
                               (!msg->completion_event || !o->cursor->overlapped);
    }
    msg->n = n;
    msg->value = 1;
}
// The event is a handle, never an address. Validate it before changing data.
static u32 transfer_event(unsigned owner, u32 number, SyncObject **out) {
    *out = 0;
    if (!number)
        return 0;
    Handle *h = lookup(owner, number);
    if (!h || !h->sync || h->sync->kind != OpenEvent)
        return 6;
    if (!(h->rights & CanChange))
        return 5;
    *out = h->sync;
    return 0;
}
// File contents, cursor and signal become visible at one broker turn.
static void disk_request(unsigned owner, Handle *o, Message *msg) {
    SyncObject *event;
    u32 rejection = transfer_event(owner, msg->completion_event, &event);
    if (rejection) {
        msg->error = rejection;
        msg->value = msg->n = 0;
        return;
    }
    FileCursor *cursor = o ? o->cursor : 0;
    IoPort *port = cursor ? cursor->port : 0;
    unsigned requested = msg->n;
    int reading = msg->op == ReadAtDisk || msg->op == ReadLarge;
    // On ordinary short ReadDisk/WriteDisk requests c is the thread slot.
    unsigned mode = msg->op == ReadDisk || msg->op == WriteDisk ? 0 : msg->c & ~DiskPositionMask;
    int delay = mode == (DiskWithContext | DiskWaitStatus) && reading && !event;
    if (delay)
        mode = DiskWithContext;
    if ((mode && mode != DiskWithContext && mode != DiskWithRoutine) ||
        (port && (port->owner != owner || mode == DiskWithRoutine))) {
        msg->error = 87;
        msg->value = msg->n = 0;
        return;
    }
    msg->c &= DiskPositionMask;
    int post = port && mode == DiskWithContext;
    if (post && (cursor->modes & FileSkipPacket)) {
        // Only an EOF completion can fail after admission on this disk.
        u64 pos = ((u64)msg->b << 32) | msg->a;
        post = reading && requested && pos >= o->file->length;
    }
    if (post && port->count + port->reserved == PortPackets) {
        msg->error = 8;
        msg->value = msg->n = 0;
        return;
    }
    disk_io(owner, o, msg);
    if (msg->value && post) {
        u32 status = reading && requested && !msg->n ? 0xc0000011u : 0;
        if (delay) {
            msg->c = DiskWaitStatus;
            cursor->completed = 0;
        }
        push_packet(port, (PortEntry){cursor->port_key, msg->io_context, status, msg->n,
                                      delay ? cursor->port_id : 0, 0});
    }
    if (event && (msg->value || (msg->error == 33 && msg->c == DiskSyncConflict)))
        signal_wait_target(event);
}
static int shareable_handle(const Handle *o) {
    return (o->file && o->cursor && !o->cursor->port) || o->sync || o->section ||
           (o->pipe && !o->cursor && o->pipe != &pipe_store->tombstone);
}
// The volume tracks live file references by scanning both handle tables.
// Other object types count their references explicitly.
static void share_handle(Handle *dst, const Handle *source, unsigned flags) {
    *dst = *source;
    dst->flags = flags;
    if (source->packet)
        source->packet->refs++;
    if (source->port)
        source->port->refs++;
    if (source->cursor)
        source->cursor->refs++;
    if (source->pipe)
        source->pipe->refs[source->side]++;
    if (source->section) {
        source->section->refs++;
        source->section->handles++;
    }
    if (source->sync)
        source->sync->refs++;
}
static void handle_attributes(unsigned owner, Message *msg) {
    Handle *o = lookup(owner, msg->value);
    msg->value = 0;
    if (!o || o->security == HandlePolicy)
        msg->error = 6;
    else if (msg->n)
        msg->error = 87;
    else if (msg->op == CopyHandle) {
        unsigned index = free_slot(owner, OpenCount);
        int local = o->port || o->packet ||
                    (o->cursor && (!o->pipe || o->pipe != &pipe_store->tombstone));
        if (msg->a > 1 || (msg->c & ~(CopyRights | CopyAndClose)) ||
            (!shareable_handle(o) && (msg->a || !local)) || (msg->c && !o->sync))
            msg->error = 50;
        else {
            if ((msg->c & CopyRights) && (msg->b & ~o->rights))
                // No discretionary access check exists to grant new rights.
                msg->error = 5;
            else if (index == OpenCount)
                msg->error = 4;
            else {
                share_handle(&handles[owner][index], o, msg->a);
                if (msg->c & CopyRights)
                    handles[owner][index].rights = msg->b;
                msg->value = issue_handle(owner, index);
            }
            // The close is part of the same broker transaction. It also
            // applies when duplication ran out of handles or access failed.
            if ((msg->c & CopyAndClose) && !(o->flags & ProtectClose))
                release(o);
        }
    } else if (msg->a & ~(Inheritable | ProtectClose))
        msg->error = 87;
    else if ((msg->a & msg->b & Inheritable) && !shareable_handle(o))
        msg->error = 50;
    else {
        o->flags = (o->flags & ~msg->a) | (msg->a & msg->b);
        msg->a = o->flags;
        msg->value = 1;
    }
    msg->n = 0;
}
static void object_request(unsigned owner, Message *msg) {
    if (msg->op == ArmChange || msg->op == RepeatChange) {
        u32 status = watch_signal(owner, msg);
        msg->value = !status;
        msg->n = 0;
        if (status)
            msg->error = status;
        return;
    }
    if ((msg->op >= QueuePipeRead && msg->op <= PollRequests) || msg->op == QueueRangeLock ||
        net_queued(msg->op)) {
        u32 status = pending_request(owner, msg);
        if (status) {
            msg->error = status;
            msg->value = msg->n = 0;
        }
        return;
    }
    if (msg->op >= NewWaitPacket && msg->op <= QueryWaitPacket) {
        msg->c = wait_packet_request(owner, msg);
        msg->n = 0;
        return;
    }
    if (msg->op >= CreatePort && msg->op <= SetPortModes) {
        u32 status = port_request(owner, msg);
        if (status)
            msg->error = status;
        return;
    }
    if (msg->op == HandleAttributes || msg->op == CopyHandle) {
        handle_attributes(owner, msg);
        return;
    }
    if (pipe_request(owner, msg))
        return;
    if (msg->op == MapSection || msg->op == UnmapSection || msg->op == FlushSection) {
        section_mapping(owner, msg);
        return;
    }
    if (msg->op >= CreateKey && msg->op <= FlushKey) {
        msg->value = registry_operation(owner, msg);
        return;
    }
    if ((msg->op >= ClipOpen && msg->op <= ClipWindowGone) ||
        (msg->op >= ClipFormatName && msg->op <= ClipNext)) {
        u32 status = clip_request(owner, msg);
        if (status)
            msg->error = status;
        return;
    }
    if (msg->op == OpenDisk || msg->op == CreateSection || msg->op == FindSection ||
        msg->op == OpenTimer || msg->op == FindTimer ||
        (msg->op >= OpenEvent && msg->op <= FindSemaphore)) {
        object_open(owner, msg);
        return;
    }
    if (msg->op >= CreateFolder && msg->op <= SetTimes) {
        folder_request(owner, msg);
        return;
    }
    if (msg->op == VolumeInfo) {
        volume_info(owner, msg);
        return;
    }
    if (msg->op >= PathDetails && msg->op <= UnlinkDisk) {
        path_request(owner, msg);
        return;
    }
    if (msg->op == QueryDirectory) {
        directory_request(owner, msg);
        return;
    }
    if (msg->op >= FileDetails && msg->op <= SetDiskAttributes) {
        file_details(owner, msg);
        return;
    }
    if (msg->op == StartCopyDisk || msg->op == StepCopyDisk) {
        copy_disk_request(owner, msg);
        return;
    }
    if ((msg->op >= AttributesDisk && msg->op <= CopyDisk) || msg->op == ReplaceDisk) {
        disk_names(msg);
        return;
    }
    if (msg->op == BeginWait || msg->op == SignalWait || msg->op == RetireThread ||
        msg->op == CancelObjectWait) {
        sync_control(owner, msg);
        return;
    }
    Handle *o = lookup(owner, msg->value);
    if (msg->op == ChangeByteRange) {
        range_request(owner, o, msg);
        return;
    }
    if (msg->op >= SeekDisk && msg->op <= TypeDisk) {
        disk_position(o, msg);
        return;
    }
    if (msg->op == ReadDisk || msg->op == WriteDisk || msg->op == ReadAtDisk ||
        msg->op == WriteAtDisk || long_transfer(msg->op)) {
        disk_request(owner, o, msg);
        return;
    }
    msg->value = 0;
    msg->n = 0;
    if (msg->op == FlushDisk || msg->op == CommitDisk) {
        if (!o || !o->file)
            msg->error = 6;
        else if (!(o->rights & 2))
            msg->error = 5;
        else
            msg->value = 1;
    } else if (msg->op == NetCloseEvent) {
        if (!o || !o->sync || o->sync->kind != OpenEvent || (o->flags & ProtectClose)) {
            msg->error = 6;
            return;
        }
        release(o);
        msg->value = 1;
    } else if (o && msg->op == CloseObject) {
        if (o->security == HandlePolicy || (o->flags & ProtectClose)) {
            msg->error = 6;
            return;
        }
        release(o);
        msg->value = 1;
    } else {
        sync_change(owner, o, msg);
    }
}
