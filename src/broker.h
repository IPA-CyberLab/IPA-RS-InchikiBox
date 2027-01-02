#include "session.h"
#include "traywire.h"
#include "encoding.h"
#include "pagechannel.h"
#include "harden.h"
#include "quota.h"
typedef struct {
    int request[2], reply[2];
    long pid;
    unsigned thread_mask, thread_total;
    u64 created_at, finished_at, kernel_time, user_time;
    Allowance budget;
    Message pending;
} Channel;
static Channel channels[Clients];
static int requests[2], replies[2], worker, input_pipe;
static unsigned clients;
static int archive_reader, source_reader;
// Only the two trusted helpers own these pipes. Bytes are readiness
// signals, never payload. The parent retains its own control endpoints.
typedef struct {
    int ready[2], ack[2];
} MediaLink;
static MediaLink link_media;
static int linked_archive, zip_peer;
static int pair_input, pair_output;
typedef struct {
    long pid;
    int in, out;
} VerifierPipe;
enum { MediaReader = 2, CacheWriter = 3, HelperCount = 4 };
static VerifierPipe reader[HelperCount];
static struct {
    unsigned step, pos, failed;
} verifier;
static unsigned standard_type[3];
#include "delivery.h"
static long transfer(int op, int fd, void *data, unsigned n) {
    long r;
    do
        r = call(op, fd, data, n);
    while (r == -4);
    return r;
}
static int exact(int op, int fd, void *data, unsigned n) {
    while (n) {
        long r = transfer(op, fd, data, n);
        if (r <= 0)
            return 0;
        data = (u8 *)data + r;
        n -= r;
    }
    return 1;
}
static int archive_wire(int op, int fd, const Message *m);
// One extra service record for the sole installation in progress. Its
// private worker and broker copies cannot alias the shared I/O buffer.
enum { ServiceManifestBytes = 7168 };
static u8 service_manifest[ServiceManifestBytes];
static int separate_manifest(const Message *m);
static int accept_manifest(int fd, const Message *m);
// A wait request with exactly one encoded deadline has just eight extra
// bytes. Its flags and runnable mask fit in a single word, leaving two
// words in the fixed header for that deadline. No change to n or credits.
// Replies still carry the wake mask, command, last error and notifications.
// An empty wake mask means every individual status pair is zero.
enum { PacketHead = __builtin_offsetof(Message, data) };
_Static_assert(ThreadLimit == 8 && __builtin_offsetof(Message, c) ==
                                      __builtin_offsetof(Message, b) + 4,
               "wait packet header");
static int wait_write(int fd, Message *m, int reply) {
    unsigned cap = ThreadLimit * (reply ? 8 : 16);
    if (m->n > cap || m->n % 8)
        return 0;
    if (!reply && m->n == 8) {
        if (m->a > 1 || m->c > 1 || m->b >> ThreadLimit)
            return 0;
        u8 head[PacketHead];
        memcpy(head, m, sizeof head);
        encode(head + __builtin_offsetof(Message, a), 4, m->a | m->c << 1 | m->b << 2);
        memcpy(head + __builtin_offsetof(Message, b), m->data, 8);
        return exact(Write, fd, head, sizeof head);
    }
    unsigned n = reply && !m->value ? 0 : m->n;
    return exact(Write, fd, m, PacketHead + n);
}
static int wait_read(int fd, Message *m, int reply) {
    unsigned cap = ThreadLimit * (reply ? 8 : 16);
    if (m->n > cap || m->n % 8)
        return 0;
    if (!reply && m->n == 8) {
        if (m->a >> (ThreadLimit + 2))
            return 0;
        encode(m->data, 4, m->b);
        encode(m->data + 4, 4, m->c);
        m->b = m->a >> 2;
        m->c = (m->a >> 1) & 1;
        m->a &= 1;
        return 1;
    }
    if (reply && !m->value) {
        memset(m->data, 0, m->n);
        return 1;
    }
    return exact(Read, fd, m->data, m->n);
}
static int packet(int op, int fd, Message *m, int reply) {
    if (op == Write && m->op == WaitBatch)
        return wait_write(fd, m, reply);
    if (submission && !reply && op == Write && m->op == StageArchive) {
        if (!worker || fd != requests[1])
            return 0;
        // Publish the frame before the header. The worker must wait for
        // the broker reply before reusing it, just as for pipe payloads.
        __atomic_thread_fence(__ATOMIC_RELEASE);
    }
    if (reply && op == Write && delivery_op(m->op)) {
        u8 *page = delivery_out(fd);
        if (page) {
            const u8 *source = delivery_buffer(m);
            if (worker || !source)
                return 0;
            memcpy(page, source, m->n);
            __atomic_thread_fence(__ATOMIC_RELEASE);
            return exact(op, fd, m, __builtin_offsetof(Message, data));
        }
    }
    if (!exact(op, fd, m, PacketHead))
        return 0;
    if (op == Read && m->op == WaitBatch)
        return wait_read(fd, m, reply);
    if (reply && op == Read && receiver && delivery_op(m->op)) {
        u8 *target = delivery_buffer(m);
        if (!worker || fd != replies[0] || !target)
            return 0;
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        memcpy(target, receiver, m->n);
        return 1;
    }
    if (!reply &&
        (m->op == ReadAtDisk || m->op == WriteAtDisk || long_transfer(m->op) ||
         net_queued(m->op) || m->op == QueueRangeLock ||
         (m->op >= QueuePipeRead && m->op <= QueueDirectory)) &&
        (m->c & DiskWithContext) && !exact(op, fd, &m->io_context, 8))
        return 0;
    if (m->op == ReadCodePage)
        return reply ? (!m->n || (m->n == CodePage && exact(op, fd, m->data, CodePage)))
                     : m->n == CodePage;
    if (m->op == CacheArchive || m->op == ReadImageFrame)
        return !m->n;
    if (m->op == UpdateCaret || m->op == ReadGuiThread) {
        if (!m->n)
            return 1;
        unsigned bytes = m->op == UpdateCaret && m->b ? 2 * CaretBytes : CaretBytes;
        return (m->op == ReadGuiThread) == !!reply && m->n == bytes &&
               exact(op, fd, m->data, bytes);
    }
    if (m->op == ReadUdpState)
        return reply ? m->n == UdpStateBytes && exact(op, fd, m->data, UdpStateBytes) : !m->n;
    if (m->op == ReadNetTotals)
        return reply ? m->n == NetTotalBytes && exact(op, fd, m->data, NetTotalBytes) : !m->n;
    if (m->op == DigestDisk)
        return reply ? (m->value ? !m->n : m->n == 32 && exact(op, fd, m->data, 32)) : !m->n;
    if (m->op == StageArchive) {
        if (reply)
            return !m->n;
        return archive_wire(op,fd,m);
    }
    if (m->op == ReadPackage)
        return m->n <= VolumeBytes && (!reply || exact(op, fd, transfer_bytes, m->n));
    if (long_transfer(m->op) || m->op == ReadImage) {
        int data = reply ? (m->op == ReadLarge || m->op == ReadImage) : m->op == WriteLarge;
        return m->n <= VolumeBytes && (!data || exact(op, fd, transfer_bytes, m->n));
    }
    if (m->n > FileBytes) {
        // Accept the two consecutive fields only from the active service
        // on a fresh prepare. No subsequent request can change that copy.
        if (reply || !separate_manifest(m) ||
            (op == Read ? !accept_manifest(fd, m) : op != Write || !worker || fd != requests[1]))
            return 0;
        return exact(op, fd, m->data, m->n - m->service_bytes) &&
               exact(op, fd, service_manifest, m->service_bytes);
    }
    if (m->op == TrayRequest)
        return (reply ? (m->n == 0 || m->n == 16) : m->n <= TrayWireLimit) &&
               exact(op, fd, m->data, m->n);
    if (m->op == FileProtection || m->op == OpenTimer || m->op == FindTimer)
        return exact(op, fd, m->data, m->n);
    if (m->op == IdentityCatalog)
        return m->n <= DirectoryBytes && exact(op, fd, m->data, m->n);
    if (m->op == ShareCatalog)
        return m->n <= ShareBytes && exact(op, fd, m->data, m->n);
    if (m->op >= LogOpen && m->op <= LogWatch) {
        int payload = reply ? m->op == LogRead : m->op == LogOpen || m->op == LogReport;
        return payload ? exact(op, fd, m->data, m->n) : !m->n;
    }
    // The classic request uses n as an output capacity and has no
    // payload. Extended controls send only the bounded UTF-16 comment.
    if (!reply && m->op == ScControl && m->view)
        return m->view == 1 && m->n <= ScCommentBytes && !(m->n & 1) &&
               exact(op, fd, m->data, m->n);
    if (m->op == ScWatch || m->op == ScUnwatch || m->op == ScReceive) {
        if (!m->n)
            return 1;
        if (!reply || m->op != ScReceive)
            return 0;
        int name = m->a == ScCreated || m->a == ScDeleted;
        return (name ? !(m->n & 1) && m->n <= ScNoticeBytes : m->n == 36) &&
               exact(op, fd, m->data, m->n);
    }
    if (m->op == ScEnumerate)
        return reply ? m->n <= ScEnumLimit * ScEnumBytes && !(m->n % ScEnumBytes) &&
                           exact(op, fd, m->data, m->n)
                     : !m->n;
    if (m->op == ScLookup)
        return m->n < NameUnits * 2 && !(m->n & 1) && exact(op, fd, m->data, m->n);
    if (m->op == ProductFeatureUse)
        return reply ? !m->n : m->n > 38 && m->n <= 76 && exact(op, fd, m->data, m->n);
    if (m->op == RemoveApplication)
        return reply ? !m->n : m->n == 2 * 38 && exact(op, fd, m->data, m->n);
    if (m->op == SessionAtom || m->op == ClipFormatName)
        return m->n <= AtomBytes && exact(op, fd, m->data, m->n);
    int payload =
        reply ? (m->op == ListWindows || m->op == ProcessInfo || m->op == ReadTasks || m->op == ReadMedia || m->op == NetworkReceive || m->op == NetReceive || m->op == BlitRead || m->op == ScanFolder || m->op == ReadAttributes ||
                 m->op == ReadTimes || m->op == InspectPopup || m->op == ReadCaption ||
                 m->op == ReceiveWindow || m->op == PipePeek || m->op == QueuePipeRead ||
                 m->op == QueueNetRead || m->op == QueueDirectory || m->op == CollectRequest || m->op == ReadPort ||
                 m->op == QueryInterfaceClass || m->op == QueryNodeFields || m->op == NextIrp || m->op == DeviceControl || m->op == NativeDevice ||
                 m->op == CommandLine || m->op == AcquireView ||
                 m->op == Input || m->op == ReadDisk || m->op == ClipRead || m->op == ClipFormats || m->op == ReadAtDisk ||
                 m->op == QueryValue || m->op == ReadValueInfo || m->op == IndexValue ||
                 m->op == ReadKeyInfo || m->op == IndexKey || m->op == FileDetails ||
                 m->op == PathDetails || m->op == VolumeInfo || m->op == QueryDirectory ||
                 m->op == QueryProduct || m->op == ScConfig || m->op == ScQuery || m->op == ScControl || m->op == ScName)
              : (m->op == ScConfig || m->op == NetworkQuery || m->op == DeployFiles || m->op == PrepareArchive ||
                 m->op == QueueNetWrite || m->op == NetSend || m->op == ResolveDns || m->op == BlitWrite || (m->op >= CreateFolder && m->op <= ScanFolder) ||
                 m->op == SetTimes || m->op == VolumeInfo || m->op == PublishWindow ||
                 m->op == MovePopup || m->op == SavePlacement || m->op == SearchWindow ||
                 m->op == ChangeByteRange || m->op == QueueRangeLock || m->op == ChangeDetails ||
                 m->op == SetDiskAttributes || m->op == QueryDirectory ||
                 (m->op >= PathDetails && m->op <= UnlinkDisk) || m->op == RenameWindow ||
                 m->op == SetWindowBar || m->op == SetMenuPanel || m->op == SendWindow ||
                 m->op == PostWindow || m->op == NewPipe || m->op == QueuePipeWrite ||
                 m->op == PostPort || m->op == BindWaitPacket ||
                 m->op == AwaitPipe || m->op == DeviceReady || m->op == PublishInterfaceFields || m->op == PublishNodeFields ||
                 m->op == NativeDeviceOpen || m->op == CompleteIrp || m->op == DeviceControl ||
                 m->op == NativeDevice || m->op == Launch || m->op == Output ||
                 m->op == ErrorOutput || m->op == Diagnostic ||
                 m->op == ScCreate || m->op == ScOpen || m->op == ScStart || m->op == ScRegister ||
                 m->op == ScReport ||
                 (m->op >= CreateKey && m->op <= FlushKey) ||
                 (m->op >= AttributesDisk && m->op <= CopyDisk) || m->op == ReplaceDisk ||
                 m->op == StartCopyDisk ||
                 m->op == PaintText ||
                 m->op == RenderList || m->op == MeasureText || m->op == ClipPut ||
                 m->op == WriteDisk || m->op == WriteAtDisk || m->op == OpenDisk ||
                 (m->op >= OpenEvent && m->op <= FindSemaphore) || m->op == CreateSection ||
                 m->op == FindSection || m->op == FinishView || m->op == BeginWait ||
                 m->op == SignalWait);
    return !payload || exact(op, fd, m->data, m->n);
}
static int worker_failed;
static void diagnostic(const char *s, int fatal) {
    unsigned n = 0;
    while (n < Chunk && s[n])
        n++;
    if (!worker) {
        exact(Write, 2, (void *)s, n);
        return;
    }
    Message msg = {.op = Diagnostic, .n = n, .a = fatal};
    for (unsigned i = 0; i < n; i++)
        msg.data[i] = s[i];
    if (!packet(Write, requests[1], &msg, 0))
        quit(255);
}
static void say(const char *s) {
    diagnostic(s, 0);
}
static void hex(u64 x) {
    char buf[19] = "0x0000000000000000";
    for (int i = 17; i >= 2; i--, x >>= 4)
        buf[i] = "0123456789abcdef"[x & 15];
    say(buf);
}
static _Noreturn void fail(const char *s, u64 x);
// Reserve private, non-executable pages before the seccomp barrier. Only
// touched pages need backing. No mapped file can change underneath the loader.
static u8 *reserve(u64 n) {
    long p = sys(Map, 0, n, 3, 0x22, -1);
    if (p <= 0) {
        say("inchiki: requested private bytes ");
        hex(n);
        say("\n");
        fail("anonymous mapping", -p);
    }
    return (u8 *)p;
}
static u64 utc_filetime(void) {
    long utc[2];
    if (call(Clock, 0, utc, 0) || utc[0] < -11644473600l)
        fail("UTC clock", 0);
    return ((u64)utc[0] + 11644473600ul) * 10000000ul + utc[1] / 100;
}
#include "state.h"
#include "media.h"
static void restrict_syscalls(void) {
    struct filter {
        u16 code;
        u8 yes, no;
        u32 k;
    };
    // seccomp_data offsets: nr 0, arch 4, args[0] 16 (little-endian).
#define ALLOW_FD(op, fd)                                                                           \
    {21, 0, 3, op}, {32, 0, 0, 16}, {21, 0, 1, fd}, {6, 0, 0, 0x7fff0000}, {                       \
        32, 0, 0, 0                                                                                \
    }
    unsigned in = worker ? replies[0] : channels[0].request[0],
             out = worker ? requests[1] : channels[0].reply[1];
    int private_link = worker && ((linked_archive && source_reader) || zip_peer);
    _Static_assert(Clients == 5, "update per-channel seccomp rules");
    struct filter f[] = {
        {32, 0, 0, 4},
        {21, 1, 0, Audit},
        {6, 0, 0, 0},
        {32, 0, 0, 0},
        {21, 0, 1, Exit},
        {6, 0, 0, 0x7fff0000},
        ALLOW_FD(Read, in),
        ALLOW_FD(Write, out),
        ALLOW_FD(Read, worker || clients < 2 ? in : (unsigned)channels[1].request[0]),
        ALLOW_FD(Write, worker || clients < 2 ? out : (unsigned)channels[1].reply[1]),
        ALLOW_FD(Read, worker || clients < 3 ? in : (unsigned)channels[2].request[0]),
        ALLOW_FD(Write, worker || clients < 3 ? out : (unsigned)channels[2].reply[1]),
        ALLOW_FD(Read, worker || clients < 4 ? in : (unsigned)channels[3].request[0]),
        ALLOW_FD(Write, worker || clients < 4 ? out : (unsigned)channels[3].reply[1]),
        ALLOW_FD(Read, worker || clients < 5 ? in : (unsigned)channels[4].request[0]),
        ALLOW_FD(Write, worker || clients < 5 ? out : (unsigned)channels[4].reply[1]),
        ALLOW_FD(Read, worker || !reader[0].pid ? in : (unsigned)reader[0].in),
        ALLOW_FD(Write, worker || !reader[0].pid ? out : (unsigned)reader[0].out),
        ALLOW_FD(Read, worker || !reader[1].pid ? in : (unsigned)reader[1].in),
        ALLOW_FD(Write, worker || !reader[1].pid ? out : (unsigned)reader[1].out),
        ALLOW_FD(Read, worker || !reader[MediaReader].pid ? in : (unsigned)reader[MediaReader].in),
        ALLOW_FD(Write, worker || !reader[MediaReader].pid ? out : (unsigned)reader[MediaReader].out),
        ALLOW_FD(Read, worker || !reader[CacheWriter].pid ? in : (unsigned)reader[CacheWriter].in),
        ALLOW_FD(Write, worker || !reader[CacheWriter].pid ? out : (unsigned)reader[CacheWriter].out),
        ALLOW_FD(Read, private_link ? (unsigned)pair_input : in),
        ALLOW_FD(Write, private_link ? (unsigned)pair_output : out),
        {21, 0, 1, worker ? Exit : Poll},
        {6, 0, 0, 0x7fff0000},
        {21, 0, 1, worker ? Exit : Clock},
        {6, 0, 0, 0x7fff0000},
        ALLOW_FD(Read, worker ? in : 0),
        ALLOW_FD(Write, worker ? out : 1),
        ALLOW_FD(Write, worker ? out : 2),
        ALLOW_FD(state_fd < 0 || (worker && !archive_reader) ? Exit : Pread, state_fd),
        ALLOW_FD(media_fd < 0 || (worker && !source_reader) ? Exit : Pread, media_fd),
        ALLOW_FD(state_fd < 0 || worker || inspect_state ? Exit : Pwrite, state_fd),
        ALLOW_FD(state_fd < 0 || worker || inspect_state ? Exit : DataSync, state_fd),
        {21, 0, 1, worker ? Exit : Wait4},
        {6, 0, 0, 0x7fff0000},
        {6, 0, 0, 0x50001}};
#undef ALLOW_FD
    struct {
        u16 count;
        struct filter *code;
    } prog = {sizeof f / sizeof *f, f};
    if (call(Prctl, 38, 1, 0) || call(Prctl, 22, 2, &prog))
        fail("seccomp setup", worker);
    if (sys(Map, 0, 4096, 3, 0x22, -1) != -1 || call(Socket, 2, 1, 0) != -1 ||
        call(UnmapHost, 0, 0, 0) != -1 || call(OpenAt, -100, "/", 0) != -1 ||
        call(Clone, -1, 0, 0) != -1 || call(Write, 999, 0, 0) != -1 ||
        call(Read, 999, 0, 0) != -1 || call(Pread, in, 0, 0) != -1 ||
        call(Pwrite, out, 0, 0) != -1 || call(DataSync, out, 0, 0) != -1)
        fail("seccomp self-test", worker);
    if (inspect_state && state_fd >= 0 &&
        (call(Pwrite, state_fd, 0, 0) != -1 || call(DataSync, state_fd, 0, 0) != -1))
        fail("read-only state filter", 0);
    if (media_fd >= 0 && (call(Pwrite, media_fd, 0, 0) != -1 || call(Read, media_fd, 0, 0) != -1 ||
                          call(Write, media_fd, 0, 0) != -1 || call(DataSync, media_fd, 0, 0) != -1))
        fail("read-only media filter", 0);
    if (submission && call(ProtectDelivery, submission, submission_size, 3) != -1)
        fail("submission filter", worker);
    if (receiver && call(ProtectDelivery, receiver, receiver_size, 3) != -1)
        fail("read-only delivery filter", 0);
    if (worker)
        for (unsigned i = 0; i < clients; i++) {
            if ((channels[i].reply[0] != (int)in && call(Read, channels[i].reply[0], 0, 0) != -1) ||
                (channels[i].request[1] != (int)out &&
                 call(Write, channels[i].request[1], 0, 0) != -1))
                fail("peer pipe not denied", i);
        }
}
static u64 session_start;
static int install_usage;
static void report_staging(const Message *m);
static void report_input(const char *phase);
static struct {
    u64 calls, metadata, bytes, waits, clocks;
} input_usage;
static void report_helper(unsigned which, unsigned status, const long *usage);
#include "zipworker.h"
static u64 monotonic(void) {
    long t[2];
    if (call(Clock, 1, t, 0))
        fail("clock", 0);
    return t[0] * 1000000000ul + t[1];
}
#include "display.h"
static void refresh_idle(unsigned owner, Message *m);
static void respond(Channel *c) {
    advance_requests();
    unsigned owner = c - channels;
    if (c->pending.op == CloseObject && c->pending.value)
        c->pending.a = timer_bound[owner];
    c->pending.notices = pipe_notice(owner);
    if (pipe_store)
        c->pending.notices |= pipe_store->held[owner] << RequestLimit;
    refresh_idle(owner, &c->pending);
    if (!packet(Write, c->reply[1], &c->pending, 1))
        fail("IPC reply", 0);
    c->pending.op = 0;
}
#pragma clang section bss = "ib_station"
#include "eventstore.h"
#pragma clang section bss = ""
#include "scm.h"
#include "inspectstate.h"
#include "dnsbroker.h"
#include "networkhost.h"
#include "waitwire.h"
static int separate_manifest(const Message *m) {
    return m->op == PrepareArchive && machine_install() && archive_capacity && m->n > FileBytes &&
           m->service_bytes >= 8 && m->service_bytes <= ServiceManifestBytes &&
           m->service_bytes < m->n && m->n - m->service_bytes <= FileBytes;
}
#include "deployfiles.h"
#include "appremove.h"
#include "family.h"
#include "tasklist.h"
#include "policybroker.h"
#include "sharebroker.h"
#include "accountbroker.h"
#include "devbus.h"
#pragma clang section bss = "ib_station"
#include "desk.h"
#pragma clang section bss = ""
// Never share credits across pipes, processes, or repeated DLL loads.
// Arm this schedule only after the installer's media read phase is sealed.
// No desktop or installer credit can be spent by this worker. A program
// starts with one ticket. A second request cannot reuse a previous serial,
// change the owner or extend CPU time, IPC, memory or the wall deadline.
static unsigned program_issued;
static int next_program_slice(unsigned owner, const Message *m, u64 now) {
    if (m->op != NextProgramSlice || interactive || !program_issued ||
        program_slices > InstallSlices || program_issued >= program_slices ||
        now - session_start >= InstallSeconds * 1000000000ul ||
        m->a != program_issued + 1 || m->value != (u64)program_issued * StepBurst ||
        m->n || m->b || m->c || m->inherit)
        return 0;
    if (deferred.slot) {
        if (!program_worker(owner) || owner >= clients || program_phase != ProgramRunning)
            return 0;
    } else if (owner || clients != 1 || state_path || media_path || install_slices)
        return 0;
    ++program_issued;
    return 1;
}
static u32 issued_slice;
static int next_install_slice(unsigned owner, const Message *m, u64 now) {
    if ((!installer_only && !split_network) || service_clients() != install_participants() ||
        owner != 1 || !issued_slice ||
        install_slices > InstallSlices || issued_slice >= install_slices || action_reads ||
        now - session_start >= InstallSeconds * 1000000000ul ||
        m->a != issued_slice + 1 || m->value != (u64)issued_slice * StepBurst ||
        m->n || m->b || m->c || m->inherit)
        return 0;
    ++issued_slice;
    return 1;
}
#define QUEUE_WAIT 0xfffffffffffff002ul
#define WINDOW_WAIT 0xfffffffffffff003ul
// EmptyClipboard sends WM_DESTROYCLIPBOARD synchronously. Only one
// process can have the clipboard open, hence at most one blocked sender.
static struct {
    unsigned source, target;
    int issued;
} notification;
static int clipboard_pending(unsigned owner) {
    return notification.target == owner + 1 && !notification.issued;
}
static u32 input_types(unsigned owner) {
    u32 mask = desk[owner].count ? QsPosted : 0;
    if (desk[owner].deactivate || desk[owner].activate ||
        (sent[owner].sender && !sent[owner].issued) || clipboard_pending(owner))
        mask |= QsSend;
    for (unsigned j = 0; j < key_count[owner]; j++)
        mask |= input_class(inputs[owner][(key_head[owner] + j) % QueueLength].message);
    return mask;
}
// One IPC channel per PE. The interpreter sends the event handles and
// absolute deadlines of all its sleeping threads in a single request.
static int isolated_scope(unsigned owner) {
    // No other actor can signal this set before the next worker RPC.
    // The installer client is blocked in the broker on this exact request.
    int alone = !owner && clients == 1 && !service_mode && !desktop && !device_mode;
    int transaction = owner == 1 && ((installer_only && clients == 2) || peer_parked()) &&
        net_host.active == InstallerPort + 1 && !net_host.requester && net_host.claimed &&
        channels[0].pending.op == NetworkQuery;
    return (alone || transaction) && !armed_timers &&
        (!pipe_store || !(pipe_store->active[owner] | pipe_store->ready[owner]));
}
#include "timedpoll.h"
static int isolated_poll(unsigned owner, const Message *m) {
    return isolated_scope(owner) && idle_poll_key(m);
}
// Preserve an existing empty-poll proof only on operations that cannot
// create or signal a wait object, run a timer or advance a peer. Recheck
// isolation at reply time. This field is unused by these four requests.
static void refresh_idle(unsigned owner, Message *m) {
    if (poll_due && (owner != 1 || m->notices || !isolated_scope(1) ||
                     (m->op == Timestamp && m->value >= poll_due)))
        cancel_timed_poll();
    if (m->inherit && passive_rpc(m->op)) {
        int media = m->op == ReadMedia || m->op == ReadPackage;
        m->inherit = m->inherit == 1 && !m->notices && (!media || !m->value) &&
                     isolated_scope(owner);
    }
}
// This automatic service does not belong to the operator desktop.
// It may report state, wait for SCM commands, use private event IPC
// and receive its own pinned image. New operations default to denied.
static int background_service(unsigned owner) {
    return owner == 1 && service_client_package[0] && workspace;
}
static int background_request(unsigned op) {
    switch (op) {
    case Diagnostic:
    case ReadImage:
    case Timestamp:
    case FileTimeNow:
    case ScName:
    case ScDispatch:
    case ScRegister:
    case ScReport:
    case ScAcknowledge:
    case PublishThread:
    case RetireThread:
    case OpenEvent:
    case Signal:
    case CloseObject:
    case BeginWait:
    case CancelObjectWait:
    case WaitBatch:
        return 1;
    }
    return 0;
}
static int background_wait(u64 id) {
    return !id || id == CONTROL_WAIT || id - WAIT_SET_BASE < ThreadLimit;
}
static void service_waiters(unsigned owner, u64 *limit, int *input) {
    Channel *channel = &channels[owner];
    Message *m = &channel->pending;
    // An infinite deadline cannot expire. The peer can remain parked
    // for thousands of unrelated requests. Keep checking its objects,
    // timers and notifications, but sample time only if it can matter.
    u64 now = 0;
    if (armed_timers) {
        now = monotonic();
        expire_timers(now);
    } else {
        for (unsigned off = 0; off < m->n; off += 16)
            if (decode(m->data + off + 8, 8) != ~0ul) {
                now = monotonic();
                break;
            }
    }
    u32 awake = 0;
    u8 replies[ThreadLimit * 8] = {0};
    unsigned command = 0;
    // The worker must publish the bytes and status before a waiter is
    // allowed to consume the event or start a completion routine.
    if (pipe_store && pipe_store->ready[owner]) {
        m->a = m->b = m->n = m->value = 0;
        m->c = PipeDeferred;
        respond(channel);
        return;
    }
    if (pool_listening[owner] || pool_ready[owner] || pool_alarm[owner]) {
        unsigned ready = pool_deadlines(owner, now ? now : monotonic(), limit);
        if (ready) {
            m->a = m->b = m->n = m->value = 0;
            m->c = ready;
            respond(channel);
            return;
        }
    }
    if (timer_bound[owner] && timer_notice_wait(owner, limit)) {
        m->a = m->b = m->n = m->value = 0;
        m->c = TimerWaitReady;
        respond(channel);
        return;
    }
    if (!owner && sc_tracked) {
        sc_capture();
        if (sc_ready) {
            m->a = m->b = m->n = m->value = 0;
            m->c = ScWaitReady;
            respond(channel);
            return;
        }
    }
    if (m->c)
        assign_packets(owner, m->b);
    for (unsigned j = 0; j < m->n; j += 16) {
        u64 id = decode(m->data + j, 8), until = decode(m->data + j + 8, 8);
        if (background_service(owner) && !background_wait(id))
            fail("unsupported background service wait", id);
        if (id - SERVICE_PORT_WAIT < SystemPorts) {
            if (!network_services || id - SERVICE_PORT_WAIT >= service_group.count ||
                owner != group_owner(id - SERVICE_PORT_WAIT))
                fail("invalid network service wait", owner);
            if (port_ready(id - SERVICE_PORT_WAIT))
                awake |= 1u << (j / 16);
            continue;
        }
        if (id - NET_WAIT_BASE < ThreadLimit) {
            int ready = net_ready(owner, id - NET_WAIT_BASE);
            if (ready < 0)
                fail("missing socket wait", id);
            if (ready)
                awake |= 1u << (j / 16);
            continue;
        }
        if (id - KEY_WAIT_BASE < ThreadLimit) {
            int ready = key_resume(owner, id - KEY_WAIT_BASE);
            if (ready < 0)
                fail("no pending registry notification", id);
            if (ready)
                awake |= 1u << (j / 16);
            continue;
        }
        if (id - PORT_WAIT_BASE < ThreadLimit) {
            int ready = port_resume(owner, id - PORT_WAIT_BASE, now >= until);
            if (!ready && armed_timers)
                packet_wait_limit(owner, id - PORT_WAIT_BASE, limit);
            if (ready < 0)
                fail("no pending port operation", id);
            if (ready)
                awake |= 1u << (j / 16);
            else if (until < *limit)
                *limit = until;
            continue;
        }
        if (id - PIPE_WAIT_BASE < ThreadLimit) {
            int ready = pipe_resume(owner, id - PIPE_WAIT_BASE, now >= until);
            if (ready < 0)
                fail("no pending pipe operation", id);
            if (ready)
                awake |= 1u << (j / 16);
            else if (until < *limit)
                *limit = until;
            continue;
        }
        if (message_wait_id(id)) {
            unsigned flags = id - MSG_WAIT_BASE;
            unsigned slot = flags & 7;
            unsigned mask = flags >> MsgShift;
            if (mask & ~QsSupported)
                fail("invalid message wait mask", mask);
            u32 status = WaitTimedOut, error = 0;
            unsigned match = mask && (input_types(owner) & mask &
                                      ((flags & MsgAvailable) ? ~0u : input_changes[owner]));
            // A posted wakeup wins over an auto-reset object, just as
            // on initial entry. Wait-all never registers both together.
            // A pulse can have completed and consumed the objects before
            // the message arrived. Its result must not be discarded.
            if ((flags & MsgObjects) && (!match || wait_sets[owner][slot].released))
                status = try_set(owner, slot, &error);
            if (status != WaitTimedOut || match || now >= until) {
                if (flags & MsgObjects)
                    wait_sets[owner][slot].n = 0;
                awake |= 1u << (j / 16);
                encode(replies + j / 2, 4, status);
                encode(replies + j / 2 + 4, 4, error);
            } else {
                if (flags & MsgObjects)
                    timer_wait_limit(owner, slot, limit);
                if (desktop && (mask & (QsHardware | QsSend)))
                    *input = owner;
                if (until < *limit)
                    *limit = until;
            }
            continue;
        }
        if (id == QUEUE_WAIT || id == WINDOW_WAIT) {
            // A wakeup is only a hint. Retrieval and filtering run on the
            // owning guest thread. Leave the input queued until its Key RPC.
            if (now >= until ||
                (id == WINDOW_WAIT &&
                 (key_count[owner] || clipboard_pending(owner) || window_pending(owner)))) {
                awake |= 1u << (j / 16);
            } else {
                if (id == WINDOW_WAIT && desktop)
                    *input = owner;
                if (until < *limit)
                    *limit = until;
            }
            continue;
        }
        ScManagerState *host = job_worker(owner) ? &installing : &scm;
        if (id == CONTROL_WAIT && service_mode &&
            (job_worker(owner) ? host->connected : group_channel(owner) && *group_connected(owner))) {
            if (host->control && !host->issued &&
                (host == &installing || !split_network || group_owner(service_group.selected) == owner)) {
                command = host->control;
                host->issued = 1;
            } else if (host == &scm ? sc_idle() : host->status[1] == ServiceStopped)
                command = 0xffffffffu;
            if (command)
                awake |= 1u << (j / 16);
            continue;
        }
        u32 status = WaitTimedOut, error = 0;
        if (id) {
            if (id - WAIT_SET_BASE >= ThreadLimit)
                fail("invalid wait slot", id);
            status = try_set(owner, id - WAIT_SET_BASE, &error);
            if (status == WaitTimedOut)
                timer_wait_limit(owner, id - WAIT_SET_BASE, limit);
        }
        if (status != WaitTimedOut || now >= until) {
            if (id)
                wait_sets[owner][id - WAIT_SET_BASE].n = 0;
            awake |= 1u << (j / 16);
            encode(replies + j / 2, 4, status);
            encode(replies + j / 2 + 4, 4, error);
            continue;
        }
        if (until < *limit)
            *limit = until;
    }
    if (m->a || awake) {
        if (awake)
            m->b = 0;
        else if (isolated_poll(owner, m))
            m->b = 1;
        else
            m->b = timed_poll_hint(owner, m, now);
        m->value = awake;
        m->a = command;
        m->c = 0;
        pack_wait_results(m, replies);
        respond(channel);
    }
}
static void complete_notification(unsigned target) {
    if (notification.target != target + 1)
        return;
    Channel *sender = &channels[notification.source - 1];
    if (sender->pid && sender->pending.op == ClipEmpty) {
        object_request(notification.source - 1, &sender->pending);
        respond(sender);
    }
    notification.source = notification.target = notification.issued = 0;
}
static void handle_request(unsigned i) {
    Channel *c = &channels[i];
    Message *m = &c->pending;
    if (background_service(i) && !background_request(m->op))
        fail("unsupported background service operation", m->op);
    if (poll_due && (i != 1 || !passive_rpc(m->op) || m->inherit != 1))
        cancel_timed_poll();
    unsigned cost = m->op == RenderList ? draw_cost(m) : m->n + 1;
    // QueryNodeFields carries only a receive capacity. Charge the same
    // fixed cost as a class query, then every byte of the broker's reply.
    if (pnp_mode && registry && m->op == QueryNodeFields && m->n == PnpFieldBytes)
        cost = 1 + sizeof bus.interface_class + node_data_bytes(&registry->node);
    if (m->op == WaitBatch)
        cost += system_wait_charge(m->inherit);
    if (m->op == ScReceive)
        cost += ScNoticeBytes; // maximum of a name and SERVICE_STATUS_PROCESS
    // Approved images have a fixed byte limit and a one-way cursor.
    // Each reply is still bounded by VolumeBytes.
    // Do not spend user I/O credit on loading the executable.
    if (m->op == ReadImage || m->op == ReadPackage || m->op == StageArchive ||
        m->op == ReadCodePage)
        cost = 1;
    // Each verifier frame covers at most four of the previous reads.
    if (m->op == ReadImageFrame)
        cost = ArchiveBurst;
    // A shared submission may now fill one archive frame. Retain one
    // request credit per started pair of 64 KiB rows as before.
    if (m->op == StageArchive && submission && m->n > 2 * ArchivePage)
        cost = 2;
    // Pixel transfers have their own bounded payload. Count 256-byte blocks
    // as well as calls, independently of existing text and file accounting.
    if (m->op == BlitRead || m->op == BlitWrite || m->op == TrayRequest)
        cost = 1 + (m->n + 255) / 256;
    // Charge the temporary clear and the two swaps before accepting it.
    // A validated rectangle can only become smaller after clipping.
    if (m->op == StartClip && (m->a & 3) == TransientDC)
        cost += 1 + ((m->a >> 4 & 4095) * (m->a >> 16)) / 256;
    // An activation or caption change can also cause a complete
    // composite, even if the application never presents new pixels.
    if (workspace &&
        (m->op == MovePopup || m->op == Present || m->op == UpdateCaret ||
         m->op == PromotePopup || m->op == RetireWindow ||
         (m->op == TrayRequest && m->a != TrayRect) || m->op == SetWindowMenu ||
         m->op == SetWindowBar || m->op == SetMenuPanel ||
         ((m->op == RenameWindow || m->op == PublishFocus) && has_caption(popup_styles[i].style))))
        cost += 256;
    // Charge the owner snapshot and restoration against drawing credit.
    // Use only dimensions previously accepted by the broker.
    if (frames && (m->op == SuspendOwner || m->op == RestoreOwner))
        cost += 256 + frames->plane_bytes / (3 * 256);
    // The receive buffer size is not a payload. Debit the offsets and
    // actual data separately at dispatch, before sending them to the SYS.
    if (device_mode && i == 1 && m->op == NextIrp && m->n == IrpHeader + Chunk)
        cost = 1;
    if (!m->op || m->op > LastRequest)
        fail("IPC request", m->op);
    // Cache work is still charged once per 256 KiB frame. A forged
    // offset cannot reduce the charge for the current broker position.
    if (m->op == CacheArchive && prepared.a && staged < prepared.value) {
        unsigned span = cache_span(staged, prepared.value);
        cost = (span + ArchiveChunk - 1) / ArchiveChunk;
    }
    if (install_usage && service_cache.bytes) {
        ++input_usage.calls;
        input_usage.waits += m->op == WaitBatch;
        input_usage.clocks += m->op == Timestamp || m->op == FileTimeNow;
    }
    if (!debit(&c->budget, cost))
        fail("IPC request budget exhausted for operation", m->op);
    if (inspect_action && !action_inspection_allowed(i, m->op))
        fail("operation outside PE inspection", m->op);
    if (removal_package[0] && m->op != RemoveApplication && !inspect_allowed(m))
        fail("operation outside application maintenance", m->op);
    if (inspect_state && !inspect_allowed(m))
        fail("operation outside read-only inspection", m->op);
    if (grant.owner == i + 1 && m->op != FinishView && m->op != Diagnostic)
        fail("interrupted mapped instruction", m->op);
    if (split_network && i == peer_slot() && !peer_operation(m->op))
        fail("operation outside network service profile", m->op);
    if (m->op == ReadImageFrame) {
        if (program_worker(i) && program_permitted(m->op))
            read_program_frame(i, m);
        else if (job_worker(i) && install_request_allowed(m->op))
            read_service_frame(i, m);
        else
            fail("operation outside image frame profile", i);
        respond(c);
        return;
    }
    if (program_worker(i)) {
        if (!program_permitted(m->op))
            fail("operation outside deferred program profile", m->op);
        if (m->op == ProcessFinished) {
            if (m->n || m->b || m->c || m->value)
                fail("invalid deferred program status", i);
            program_status = m->a;
            program_phase = ProgramReported;
            m->value = 1;
            respond(c);
            return;
        }
    }
    if (m->op == RunInstallProgram) {
        if (!launch_program(i, m)) {
            m->value = 5;
            m->n = 0;
            respond(c);
        }
        return;
    }
    if (job_worker(i) && !install_request_allowed(m->op)) {
        if (!job_pipe_request(m))
            fail("operation outside installer service profile", m->op);
        respond(c);
        return;
    }
    if (device_mode && i == 1 && m->op != Diagnostic) {
        device_driver(c);
        return;
    }
    if ((m->op >= DeviceReady && m->op <= DriverDone) || m->op == PublishInterfaceFields ||
        m->op == PublishNodeFields)
        fail("driver operation from application", m->op);
    if (m->op == DigestDisk) {
        m->value = inspect_digest(i, m);
        respond(c);
        return;
    }
    if (m->op == ReadCodePage) {
        send_code(&code_source, i, m);
        respond(c);
        return;
    }
    if (m->op == ReadImage) {
        if (program_worker(i))
            read_program(m);
        else if (paged_exe)
            stream_program(i, m);
        else if (inspect_state && inspect_program_name.ch[0])
            inspect_read_program(i, m);
        else if (start_installed && job_worker(i))
            install_read(m);
        else
            read_image(i, m);
        respond(c);
        return;
    }
    if (device_mode && !i && device_user(c))
        return;
    if (m->op == NativeDeviceOpen && !device_mode)
        fail("device open outside device mode", m->op);
    if (m->op == DeviceControl || m->op == NativeDevice) {
        m->error = 6;
        m->value = m->n = 0;
        respond(c);
        return;
    }
    if (m->op == AcquireView)
        return;
    if (m->op == StartCopyDisk || m->op == StepCopyDisk ||
        m->op == OpenDisk || m->op == WriteDisk || m->op == EndDisk || m->op == CreateFolder ||
        m->op == WriteAtDisk || m->op == WriteLarge || m->op == ResizeDisk ||
        m->op == AllocateDisk || m->op == CopyDisk || m->op == ReplaceDisk || m->op == CreateKey ||
        m->op == CreateRelativeKey || m->op == DeleteKey || m->op == DeleteOpenKey ||
        m->op == SetValue || m->op == DeleteValue || m->op == MoveDisk || m->op == SetTimes ||
        m->op == ChangeDetails || m->op == SetDiskAttributes || m->op == MarkDeletion ||
        m->op == RenameDisk || m->op == CreateSection || (m->op == FinishView && m->n))
        disk_now = utc_filetime();
    if (m->op == FinishView) {
        if (!finish_view(i, m))
            fail("invalid mapped store", i);
        respond(c);
        return;
    }
    if (m->op >= Launch && m->op <= ProcessFinished) {
        u32 status = process_request(i, m);
        if (status)
            m->error = status;
        respond(c);
        return;
    }
    if (m->op == IdentityCatalog) {
        m->value = identity_request(i, m);
        respond(c);
        return;
    }
    if (m->op == ShareCatalog) {
        m->value = share_request(i, m);
        respond(c);
        return;
    }
    if (m->op == SecurityPolicy) {
        m->a = policy_request(i, m);
        respond(c);
        return;
    }
    if (m->op == PublishThread || m->op == CaptureTasks || m->op == ReadTasks ||
        m->op == QueryPidSession) {
        u32 status = task_request(i, m);
        if (status)
            m->error = status;
        respond(c);
        return;
    }
    if (m->op == RetireThread && m->a < ThreadLimit) {
        c->thread_mask &= ~(1u << m->a);
        if (child_mode && i && !m->a)
            launched[i].primary = (Completion){.done = 1, .status = m->b};
    }
    if (m->op == RemoveApplication) {
        m->value = remove_application(i, m);
        m->n = 0;
        respond(c);
        return;
    }
    if (m->op == ProductFeatureUse) {
        m->value = product_usage_request(m, m->a ? utc_filetime() : 0);
        m->n = 0;
        respond(c);
        return;
    }
    if (m->op == QueryProduct) {
        product_request(m);
        respond(c);
        return;
    }
    if (m->op == SessionAtom) {
        u32 status = atom_operation(m);
        if (status)
            m->error = status;
        respond(c);
        return;
    }
    if (m->op == NextProgramSlice) {
        if (!next_program_slice(i, m, monotonic()))
            fail("denied program slice", i);
        m->value = program_issued;
        respond(c);
        return;
    }
    if (m->op == NextInstallSlice) {
        if (!next_install_slice(i, m, monotonic()))
            fail("denied installer slice", i);
        m->value = issued_slice;
        respond(c);
        return;
    }
    if (m->op == SealActionMedia) {
        m->value = m->n ? 87 : seal_action_media(i);
        if (install_usage && i == 1 && !m->value)
            report_input("loaded");
        if (!m->value && install_slices && i == 1)
            issued_slice = 1;
        m->n = 0;
        respond(c);
        return;
    }
    if (m->op == ReadMedia || m->op == ReadPackage) {
        read_media(i, m);
        if (install_usage && service_cache.bytes && m->op == ReadMedia && !m->value) {
            ++input_usage.metadata;
            input_usage.bytes += m->n;
        }
        respond(c);
        return;
    }
    if (m->op == DeployFiles || m->op == CacheArchive ||
        (m->op >= PrepareArchive && m->op <= CommitArchive)) {
        // Only preparation and commit can stamp file objects. The
        // intermediate transfer still enforces its monotonic deadline.
        if (m->op != StageArchive && m->op != CacheArchive)
            disk_now = utc_filetime();
        deploy_request(i, m);
        if (install_usage && i == 1 && !m->value)
            report_staging(m);
        // The MSI service remains blocked until ServiceMain has reported
        // Running and the transaction is durable, or the new worker fails.
        if (!start_installed || i != 1 || job_phase != JobStarting)
            respond(c);
        return;
    }
    if (m->op == NetworkReceive || m->op == NetworkComplete) {
        net_host_worker(i, m);
        if (!net_host.active)
            clear_archive();
        respond(c);
        return;
    }
    if (m->op == NetworkQuery || (m->op == ResolveDns && network_services && (!i || job_worker(i)))) {
        if (!net_host_submit(i, m))
            respond(c);
        return;
    }
    if (m->op == ResolveDns) {
        dns_request(&loopback->dns, m, monotonic());
        respond(c);
        return;
    }
    if (m->op == ReadNetTotals || m->op == ReadUdpState) {
        if (m->op == ReadNetTotals)
            net_totals(m);
        else
            net_udp_state(m);
        respond(c);
        return;
    }
    if ((m->op >= NetSocket && m->op <= NetClose) || m->op == NetSelectEvent ||
        m->op == NetEnumEvents) {
        net_request(i, m);
        respond(c);
        return;
    }
    if (m->op >= LogOpen && m->op <= LogWatch) {
        unsigned err = log_request(i, m);
        if (err) {
            m->error = err;
            m->value = 0;
        }
        respond(c);
        return;
    }
    if ((m->op >= ScManager && m->op <= ScAcknowledge) || m->op == ScConfig || m->op == ScLookup ||
        m->op == ScEnumerate || m->op == ScWatch || m->op == ScUnwatch || m->op == ScReceive) {
        service_request(i, c);
        return;
    }
    if (m->op == FileTimeNow) {
        if (m->n)
            fail("UTC clock", i);
        m->value = utc_filetime();
        respond(c);
        return;
    }
    if (m->op == Timestamp) {
        if (m->n)
            fail("clock packet", i);
        m->value = monotonic();
        respond(c);
        return;
    }
    if (m->op == WaitBatch) {
        if (m->a > 1 || m->b >> ThreadLimit || m->c > 1 || !expand_system_waits(m))
            fail("invalid thread wait packet", i);
        if (split_network && i == peer_slot()) {
            if (m->c)
                fail("network service cannot use a completion port", i);
            for (unsigned j = 0; j < m->n; j += 16) {
                u64 id = decode(m->data + j, 8);
                if (id != CONTROL_WAIT && id - SERVICE_PORT_WAIT >= NetworkPorts)
                    fail("invalid network peer wait", i);
            }
        }
        return;
    }
    if (m->op == Key) {
        if (m->n || m->b > 3 || m->inherit)
            fail("invalid message wait", i);
        input_done(i);
        m->a = 0;
        m->value = 0;
        return;
    }
    if (m->op == QueryConnection) {
        if (m->n || m->a || m->b || m->c || m->value || !session_for_slot(i)) {
            m->error = 87;
            m->value = m->n = 0;
        } else {
            m->a = seat_events && !viewer_connected ? 4 : 0; // Disconnected or Active
            m->value = 1;
        }
        respond(c);
        return;
    }
    if (m->op == ClipListen) {
        m->value = 0;
        if (!desk[i].id)
            m->error = 1400;
        else if (m->n || m->a > 1 || desk[i].clip_listener == m->a)
            m->error = 87;
        else {
            desk[i].clip_listener = m->a;
            m->value = 1;
        }
        m->n = 0;
        respond(c);
        return;
    }
    // Never accept a worker-supplied window ID for clipboard ownership.
    if (m->op == ClipOpen || m->op == ClipWindowGone)
        m->b = desk[i].id;
    if (m->op == ClipEmpty && clip.open == i + 1 && clip.owner) {
        if (clip.owner == i + 1)
            m->a = 1; // local send before returning to the application
        else {
            notification.source = i + 1;
            notification.target = clip.owner;
            input_changes[clip.owner - 1] |= QsSend;
            notification.issued = 0;
            return;
        }
    }
    if (m->op == ClipDelivered) {
        if (notification.target != i + 1 || !notification.issued)
            fail("unexpected clipboard acknowledgement", i);
        complete_notification(i);
        respond(c);
        return;
    }
    if (m->op == ClipWindowGone && !notification.issued)
        complete_notification(i);
    if (!frames && (m->op == ListWindows || m->op == UpdateCaret ||
                    (m->op >= PublishWindow && m->op <= PointerState)))
        fail("window request in console service session", m->op);
    if (m->op == ListWindows || m->op == WatchSession || m->op == UpdateCaret ||
        (m->op >= PublishWindow && m->op <= AnswerWindow)) {
        int defer;
        u32 status = desk_request(i, m, monotonic(), &defer);
        if (status)
            m->error = status;
        if (!defer)
            respond(c);
        return;
    }
    if (m->op == TrayRequest) {
        u32 status = tray_request(i, m);
        if (status)
            m->error = status;
        respond(c);
        return;
    }
    if (m->op == PointerState) {
        pointer_request(i, m);
        respond(c);
        return;
    }
    if ((m->op >= ClipFormatName && m->op <= ClipNext) ||
        m->op == ChangeByteRange || m->op == QueueRangeLock || m->op == OpenTimer ||
        m->op == FindTimer || net_queued(m->op) || m->op == NetCloseEvent) {
        object_request(i, m);
        respond(c);
        return;
    }
    if (m->op == PoolWatchBind || m->op == PoolWatchTake || m->op == PoolDeadline ||
        m->op == PoolWatchDrop || m->op == PoolCheckEvent) {
        u32 status = pool_watch_request(i, m, monotonic);
        if (status)
            m->error = status;
        respond(c);
        return;
    }
    if (m->op == TimerReceive) {
        if (armed_timers)
            expire_timers(monotonic());
        receive_timer_notice(i, m);
        respond(c);
        return;
    }
    if (m->op == ArmTimer || m->op == StopTimer) {
        u64 now = monotonic();
        int absolute = !(m->c >> 31);
        u64 utc = m->op == ArmTimer && (absolute || (m->inherit >> 1)) ? utc_filetime() : 0;
        u32 status = change_waitable(i, m, now, utc);
        if (status)
            m->error = status;
        respond(c);
        return;
    }
    if (armed_timers &&
        (m->op == BeginWait || m->op == SignalWait || m->op == ReadPort || m->op == RetireThread ||
         m->op == BindWaitPacket || m->op == CancelWaitPacket || m->op == Pulse))
        expire_timers(monotonic());
    if (m->op == Pulse || (m->op >= NewWaitPacket && m->op <= QueryWaitPacket)) {
        object_request(i, m);
        respond(c);
        return;
    }
    if (m->op == FileProtection) {
        if (m->c)
            disk_now = utc_filetime();
        u32 status = file_security_request(i, m);
        m->value = status;
        if (!status && m->c)
            state_save();
        respond(c);
        return;
    }
    if (m->op >= Rectangle && m->op <= Present) {
        if (!frames)
            fail("drawing request in console service session", m->op);
        if (frames->modal[i] && !desk[i].id)
            fail("no dialog surface", i);
        if (m->op == RenderList)
            replay(i, m);
        else
            draw(i, m);
        respond(c);
        return;
    }
    if (desktop && (m->op == Input || m->op == Output))
        fail("desktop owns stdio", i);
    if (child_mode && i && launched[i].standard[0] &&
        (m->op == Input || m->op == Output || m->op == ErrorOutput))
        fail("child stdio redirected", i);
    if (m->op == OpenDisk && local_unc(m->data, m->n)) {
        u32 status = open_unc(m);
        if (status) {
            m->error = status;
            m->value = ~0ul;
            m->n = 0;
            respond(c);
            return;
        }
    }
    if (m->op > Present && m->op != ReplaceDisk && m->op != StartCopyDisk &&
        m->op != StepCopyDisk)
        fail("unrouted IPC request", m->op);
    if (m->op >= OpenDisk) {
        object_request(i, m);
        if ((m->op == BeginWait || m->op == SignalWait) && m->value == WaitTimedOut &&
            m->c == RetainSet && m->wait_ms && m->wait_ms != 0xffffffffu) {
            // Charge the clock as before. Start the interval after registering
            // the set, before a delayed reply can extend a short wait.
            if (!debit(&c->budget, 1))
                fail("IPC request budget exhausted for operation", Timestamp);
            u64 end = monotonic() + m->wait_ms * 1000000ul;
            m->b = (u32)end;
            m->c = end >> 32;
        }
        if (m->op == ClipClose || m->op == ClipWindowGone)
            announce_clipboard();
        if (((m->op == CloseObject || m->op == FlushDisk || m->op == CommitDisk) && m->value) ||
            (m->op == StepCopyDisk && m->b) ||
            (m->op == FlushSection && m->value && m->c) ||
            (((m->op >= DeleteDisk && m->op <= RemoveFolder) || m->op == SetTimes ||
              (m->op >= ChangeDetails && m->op <= SetDiskAttributes) || m->op == RenameDisk ||
              m->op == UnlinkDisk || m->op == ReplaceDisk) &&
             m->value) ||
            ((m->op == CloseKey || m->op == FlushKey) && !m->value))
            state_save();
        respond(c);
        return;
    }
    if (!m->n || m->n > FileBytes || (m->op == Diagnostic && m->n > Chunk))
        fail("IPC length", m->n);
    if (m->op == Diagnostic) {
        if (m->a > 1)
            fail("invalid diagnostic class", m->a);
        worker_failed |= m->a;
        if (!exact(Write, 2, m->data, m->n))
            quit(255);
        m->op = 0;
        return;
    }
    if (m->op == Input)
        return; // ppoll handles partial reads without blocking peers
    long done = transfer(Write, m->op == Output ? 1 : 2, m->data, m->n);
    if (done < 0)
        fail("host pipe error", -done);
    m->n = done;
    respond(c);
}
// Bound and submit each diagnostic as a single line. An installer may
// consume its last CPU tick before wait4 finishes reporting every child.
static int policy_reported;
static void report_query_policy(unsigned result) {
    if (!install_usage || policy_reported ||
        (!installer_refusal && !inactive_dependency && !(install_catalog && result)))
        return;
    static const char *const lines[] = {
        [QueryOK] = "inchiki: installer service query reason=inactive-service\n",
        [QueryScope] = "inchiki: installer service query reason=request-scope\n",
        [QueryUnknown] = "inchiki: installer service query reason=unknown-service\n",
        [QueryInvalid] = "inchiki: installer service query reason=invalid-query\n",
        [QueryManagerAccess] = "inchiki: installer service query reason=manager-access\n",
        [QueryServiceAccess] = "inchiki: installer service query reason=service-access\n",
        [QueryOperationAccess] = "inchiki: installer service query reason=operation-access\n",
        [QueryUnsupported] = "inchiki: installer service query reason=unsupported-configuration\n"};
    say(installer_refusal || inactive_dependency ? lines[installer_refusal] :
        "inchiki: installer service query reason=no-refusal\n");
    policy_reported = 1;
}
typedef struct {
    unsigned used;
    char text[Chunk + 1];
} UsageLine;
static void usage_text(UsageLine *line, const char *s) {
    while (*s) {
        if (line->used == Chunk)
            fail("resource summary size", line->used);
        line->text[line->used++] = *s++;
    }
    line->text[line->used] = 0;
}
static void usage_number(UsageLine *line, const char *field, u64 value) {
    char text[21];
    unsigned pos = sizeof text;
    text[--pos] = 0;
    do {
        text[--pos] = '0' + value % 10;
        value /= 10;
    } while (value);
    usage_text(line, field);
    usage_text(line, text + pos);
}
static void usage_clock(UsageLine *line) {
    usage_number(line, " elapsed-ns=", monotonic() - session_start);
    long cpu[2];
    if (!call(Clock, 2, cpu, 0) && cpu[0] >= 0 && (u64)cpu[1] < 1000000000ul)
        usage_number(line, " broker-cpu-ns=", (u64)cpu[0] * 1000000000ul + cpu[1]);
    usage_text(line, "\n");
    say(line->text);
}
// Aggregate traffic for the fixed loading phases. No offsets, names,
// individual API calls or application data are reported.
static void report_input(const char *phase) {
    if (!service_cache.bytes)
        return;
    UsageLine line = {0};
    usage_text(&line, "inchiki: input ");
    usage_text(&line, phase);
    usage_number(&line, " requests=", input_usage.calls);
    usage_number(&line, " waits=", input_usage.waits);
    usage_number(&line, " clocks=", input_usage.clocks);
    usage_number(&line, " metadata=", input_usage.metadata);
    usage_number(&line, " metadata-bytes=", input_usage.bytes);
    usage_number(&line, " package=", package_calls);
    usage_number(&line, " package-bytes=", package_bytes);
    usage_clock(&line);
    line = (UsageLine){0};
    usage_text(&line, "inchiki: polls ");
    usage_text(&line, phase);
    usage_number(&line, " attempts=", timed_poll_usage.attempts);
    usage_number(&line, " granted=", timed_poll_usage.granted);
    usage_number(&line, " scope=", timed_poll_usage.scope);
    usage_number(&line, " queues=", timed_poll_usage.queues);
    usage_number(&line, " format=", timed_poll_usage.format);
    usage_number(&line, " deadline=", timed_poll_usage.deadline);
    usage_number(&line, " other=", timed_poll_usage.other);
    usage_number(&line, " unmapped=", timed_poll_usage.unmapped);
    usage_text(&line, "\n");
    say(line.text);
}
// This reports verified staging boundaries, never publication. A broker
// that runs out of CPU cannot report its own final wait status. Take the
// process clock here, without involving the guest or sampling its code.
static void report_staging(const Message *m) {
    enum { Interval = 32 * 1024 * 1024 };
    static unsigned milestones;
    // Small installs retain the existing single completion summary.
    if (!machine_install() || !prepared.a || prepared.a != m->a || prepared.value < Interval)
        return;
    const char *phase;
    if (m->op == PrepareArchive)
        phase = "prepared";
    else if (m->op == StageArchive && staged + staged_cache == prepared.value)
        phase = "payload";
    else if (m->op == CacheArchive && staged == prepared.value)
        phase = "cache";
    else if ((m->op == StageArchive || m->op == CacheArchive) &&
             staged && !(staged % Interval))
        phase = m->op == StageArchive ? "writing" : "copying";
    else
        return;
    // A 512 MiB volume has at most 16 intermediate samples. Bound
    // diagnostics even if a worker sends another request after failure.
    if (milestones == 19)
        return;
    ++milestones;
    if (m->op == PrepareArchive || (m->op == StageArchive && staged + staged_cache == prepared.value))
        report_input(phase);
    UsageLine line = {0};
    usage_text(&line, "inchiki: staging ");
    usage_text(&line, phase);
    usage_number(&line, " bytes=", staged);
    usage_clock(&line);
}
// LP64 wait4 reports consumption even for a signalled child.
static void usage_consumed(UsageLine *line, const long *r) {
    usage_number(line, " user-us=", (u64)r[0] * 1000000 + r[1]);
    usage_number(line, " system-us=", (u64)r[2] * 1000000 + r[3]);
    if (r[4] > 0)
        usage_number(line, " maxrss-kib=", r[4]);
}
static void usage_finish(UsageLine *line, unsigned status) {
    if (status & 127)
        usage_number(line, " signal=", status & 127);
    else
        usage_number(line, " exit=", status >> 8);
    usage_text(line, "\n");
    say(line->text);
}
static void report_helper(unsigned which, unsigned status, const long *usage) {
    static const char *const names[HelperCount + 1] = {
        "service-check", "program-check", "media-reader", "cache-writer", "cabinet"};
    if (!install_usage || which > HelperCount)
        return;
    UsageLine line = {0};
    usage_text(&line, "inchiki: helper ");
    usage_text(&line, names[which]);
    usage_consumed(&line, usage);
    usage_finish(&line, status);
}
static void report_install_usage(unsigned slot, unsigned status, const long *r) {
    u64 elapsed = monotonic() - session_start;
    if (slot == 1)
        report_query_policy(0);
    UsageLine line = {0};
    usage_text(&line, program_worker(slot) ? "inchiki: usage program" :
               job_worker(slot) ? "inchiki: usage service" :
               split_network && slot == peer_slot() ? "inchiki: usage network" :
               slot ? "inchiki: usage installer" : "inchiki: usage client");
    usage_number(&line, " elapsed-ns=", elapsed);
    usage_consumed(&line, r);
    if (slot == 1)
        usage_number(&line, " issued=", issued_slice);
    if (program_worker(slot))
        usage_number(&line, " issued=", program_issued);
    usage_finish(&line, status);
}
static _Noreturn void broker(void) {
    for (unsigned i = 0; i < clients; i++) {
        call(Close, channels[i].request[1], 0, 0);
        call(Close, channels[i].reply[0], 0, 0);
    }
    // Allocate these private pages after cloning. Workers never map the
    // broker's pipe queues, registry, pending requests or frame buffers.
    struct Storage {
        Registry keys;
        PipeStore streams;
        NetStore network;
        SectionStore pages;
#ifdef IB_SESSION_IN_BROKER
        FileCursor positions[Clients * OpenCount];
        DirectoryWatch watches[WatchSlots];
        PortWait port_waits[Clients][ThreadLimit];
        Handle handles[Clients][OpenCount];
#endif
    };
    struct Storage *store = (struct Storage *)reserve(sizeof *store);
    registry = &store->keys;
#ifdef IB_SESSION_IN_BROKER
    positions = store->positions;
    watches = store->watches;
    port_waits = store->port_waits;
    handles = store->handles;
#endif
    pipe_store = &store->streams;
    loopback = &store->network;
    section_store = &store->pages;
    // A large installed service keeps an entire independent reference
    // for the lifetime of the session. Its installer and client share a
    // console-only session. No GUI operations can reach an absent plane.
    int console_service = clients > ClientLimit || ((start_installed || boot_network) && approved[2].bytes > FullExeLimit) ||
                          (boot_from_volume && approved[1].bytes > FullExeLimit);
    if (console_service) {
        if (!headless || desktop || workspace || row_stream)
            fail("large installed service requires console", clients);
        archive_rows = ArchiveBurst;
    } else {
        frames = (Framebuffer *)reserve(sizeof *frames);
        setup_planes(clients);
    }
    if (desktop)
        setup_transients(clients);
    if (workspace)
        workspace_setup();
    if (row_stream && !workspace)
        row_packet = reserve(RowLimit);
    initial_volume();
    if (state_path) {
        state_open(state_path, 0);
        if (volume_capacity > BaseVolume)
            use_state_storage();
    } else if (volume_capacity > BaseVolume)
        volume = reserve(volume_capacity);
    if (service_cache.data)
        start_verifier(call(HostPid, 0, 0, 0));
    if (media_path || paged_exe)
        open_media();
    if (service_cache.data && media_length >= 32 * 1024 * 1024 &&
        archive_capacity >= media_length &&
        archive_capacity - media_length >= service_cache.bytes + deferred.bytes) {
        long parent = call(HostPid, 0, 0, 0);
        if (call(Pipe2, link_media.ready, 0, 0) || call(Pipe2, link_media.ack, 0, 0))
            fail("cache handoff pipes", 0);
        start_helper(parent, MediaReader);
        start_helper(parent, CacheWriter);
        for (unsigned j = 0; j < 2; ++j)
            if (call(Close, link_media.ready[j], 0, 0) || call(Close, link_media.ack[j], 0, 0))
                fail("cache handoff closure", j);
    }
    if (paged_exe || deferred.slot)
        code_copy = service_cache.data ? service_cache.data : reserve(BorrowedCode);
    if (archive_capacity && media_path && system_services)
        archive_pending = service_cache.data ? service_cache.window : reserve(archive_rows * ArchiveRow);
    restrict_syscalls();
    state_load();
    if (service_client_package[0]) {
        // Registration is checked in addition to the two immutable files'
        // byte-for-byte checks below. No path from the MSI selects a worker.
        const Name *package = saved_product.fields + ProductPackage;
        for (unsigned i = 0; i < 38; ++i)
            if (package->ch[i] != service_client_package[i])
                fail("service client package does not match registration", 1625);
        if (clients != 2 || !boot_from_volume || !saved_service.bound ||
            !saved_service.name.ch[0] || saved_service.start != 2 || package->ch[38] ||
            same_disk_name(&approved[0].name, &approved[1].name))
            fail("service client requires a distinct automatic service", 193);
        for (unsigned i = 0; i < 2; ++i)
            if (!approved[i].reference || approved_library_count[i] ||
                !product_executable(&approved[i].name))
                fail("service client requires registered component files at index", i + 1);
    }
    if (application_child) {
        if (saved_service.bound || !approved[1].reference ||
            approved_library_count[1] > LibraryLimit || !product_executable(&approved[1].name))
            fail("application child requires a registered component file", 193);
        for (unsigned i = 0; i < approved_library_count[1]; ++i) {
            const Approval *dll = &approved_libraries[1][i];
            if (!dll->reference || !product_executable(&dll->name))
                fail("application DLL requires a registered component file at index", i + 1);
        }
    }
    sc_restore();
    if (boot_service)
        sc_boot_begin();
    dns_seed(&loopback->dns, monotonic());
    // Validate and pin the complete set before waking either worker. A child
    // installed by its parent is authorized later, at CreateProcess time.
    for (unsigned i = 0; i < clients; i++) {
        if (approved[i].reference && !(child_mode && i) && !(start_installed && i == 2)) {
            u32 error = pin_image(i);
            if (error)
                fail("installed PE unavailable or not approved", error);
        }
    }
    validate_font();
    if (device_mode && !service_mode)
        bus.deadline = monotonic() + 4000000000ul;
    // The volume is selected after fork. Publish its public serial with
    // the existing start byte. Deferred workers still wait for a decision
    // from the process, driver or service controller.
    u8 greeting[9 + 2 * NameUnits] = {0};
    encode(greeting, 8, volume_serial);
    for (unsigned j = 0; j < units(&session_path_folder); ++j)
        encode(greeting + 8 + 2 * j, 2, session_path_folder.ch[j]);
    greeting[sizeof greeting - 1] = '!';
    for (unsigned i = 0; i < clients; ++i) {
        if (!(child_mode && i))
            channels[i].created_at = utc_filetime();
        int deferred =
            network_services || (boot_service ? i == 0 : service_mode && i == 1) ||
            (child_mode && i) || (device_mode && !service_mode && !i);
        if (!exact(Write, channels[i].reply[1], greeting, sizeof greeting - !!deferred))
            quit(255);
    }
    struct pollfd {
        int fd;
        u16 events, revents;
    } p[Clients + 1];
    unsigned remaining = clients;
    int result[Clients] = {0};
    while (remaining) {
        if (network_services)
            net_host_progress();
        if (boot_service)
            sc_boot_progress();
        if (start_installed || boot_network)
            install_progress();
        int input = -1;
        u64 limit = ~0ul;
        u64 instant = 0;
        if (install_slices || program_slices) {
            instant = monotonic();
            limit = session_start + InstallSeconds * 1000000000ul;
            if (instant >= limit)
                fail(install_slices ? "installer deadline" : "program deadline", InstallSeconds);
        }
        if (interactive) {
            limit = session_start + Lifetime * 1000000000ul;
            if (monotonic() >= limit)
                fail("interactive desktop deadline", Lifetime);
        }
        if (device_mode) {
            issue_irp();
            if (bus.deadline) {
                if (monotonic() >= bus.deadline)
                    fail("device request timeout", bus.major);
                limit = bus.deadline;
            }
        }
        if (scm.deadline) {
            if (!instant || interactive || device_mode)
                instant = monotonic();
            if (instant >= scm.deadline)
                fail("service dispatcher timeout", scm.status[1]);
            if (scm.deadline < limit)
                limit = scm.deadline;
        }
        if (tray_deadline)
            tray_check_time(monotonic(), &limit);
        for (unsigned i = 0; i < clients; i++) {
            Channel *c = &channels[i];
            if (sent[i].deadline) {
                u64 now = monotonic();
                expire_window(i, now);
                if (sent[i].deadline && now >= sent[i].deadline)
                    fail("window reply timeout", i);
                if (sent[i].deadline && sent[i].deadline < limit)
                    limit = sent[i].deadline;
            }
            if (c->pending.op == AcquireView && !grant.owner) {
                if (!acquire_view(i, &c->pending, monotonic() + 2000000000ul))
                    fail("invalid mapped access", i);
                respond(c);
            }
            if (c->pending.op == WaitBatch)
                service_waiters(i, &limit, &input);
            if (c->pending.op == Key) {
                if (c->pending.b >= 2 && desktop && !key_count[i] && !clipboard_pending(i) &&
                    !window_pending(i) && !defer_input(&limit)) {
                    if (complete_key())
                        route_key(1);
                    else {
                        struct pollfd probe = {0, 1, 0};
                        long zero[2] = {0, 0};
                        long n = call(Poll, &probe, 1, zero);
                        if (n < 0 && n != -4)
                            fail("desktop peek", -n);
                        if (n > 0 && (probe.revents & 1))
                            read_key(1, 1);
                    }
                }
                if (c->pending.b == 3) {
                    // Inspect only. GetMessage/PeekMessage take the input.
                    c->pending.value = input_types(i);
                    c->pending.a = input_changes[i] & c->pending.value;
                    input_changes[i] = 0;
                    respond(c);
                } else if (desk[i].deactivate) {
                    input_changes[i] &= ~QsSend;
                    desk[i].deactivate = 0;
                    c->pending.a = LostForeground;
                    respond(c);
                } else if (desk[i].activate) {
                    input_changes[i] &= ~QsSend;
                    desk[i].activate = 0;
                    c->pending.a = GainedForeground;
                    c->pending.value = desk[i].id;
                    respond(c);
                } else if (window_pending(i)) {
                    input_changes[i] &= ~((sent[i].sender && !sent[i].issued) ? QsSend : QsPosted);
                    c->pending.a = WindowNotice;
                    respond(c);
                } else if (clipboard_pending(i)) {
                    notification.issued = 1;
                    input_changes[i] &= ~QsSend;
                    c->pending.a = 0x307;
                    respond(c);
                } else if (key_count[i]) {
                    int fresh;
                    InputEvent e = take_input(i, &fresh);
                    input_changes[i] &= ~input_class(e.message);
                    if (stroke_phase[i])
                        input_changes[i] |= QsKey;
                    if (interactive && fresh) {
                        if (!renew(&c->budget, c->budget.serial + 1, PipeBurst, PipeCredit,
                                   TotalPipe))
                            fail("interactive input allowance", i);
                        c->pending.inherit = c->budget.serial;
                    }
                    c->pending.a = e.message;
                    c->pending.value = e.wp;
                    c->pending.b = e.position;
                    c->pending.c = e.time;
                    respond(c);
                } else if (c->pending.b)
                    respond(c);
                else if (desktop)
                    input = i;
                else if (remaining < 2)
                    fail("empty message queue without input", i);
            }
            if (c->pending.op == Input)
                input = i;
        }
        // A later channel's deadline can wake an earlier blocked sender.
        // Build the poll set only after every possible reply in this pass.
        for (unsigned i = 0; i < clients; i++) {
            Channel *c = &channels[i];
            p[i] = (struct pollfd){c->pid ? c->request[0] : -1, c->pending.op ? 0 : 1, 0};
        }
        if (grant.owner) {
            if (monotonic() >= grant.deadline)
                fail("mapped instruction timeout", grant.owner);
            if (grant.deadline < limit)
                limit = grant.deadline;
        }
        if (input >= 0 && defer_input(&limit))
            input = -1;
        if (desktop && complete_key()) {
            if (route_key(input >= 0))
                continue;
            input = -1;
        }
        int ahead = seat_events && !complete_key();
        p[clients] = (struct pollfd){input < 0 && !ahead ? -1 : 0, 1, 0};
        long ts[2], *timeout = 0;
        if (limit != ~0ul || poll_due) {
            u64 now = monotonic();
            check_timed_poll(now, &limit);
            u64 delta = limit > now ? limit - now : 0;
            ts[0] = delta / 1000000000ul;
            ts[1] = delta % 1000000000ul;
            if (limit != ~0ul)
                timeout = ts;
        }
        long ready = call(Poll, p, clients + 1, timeout);
        if (poll_due && ready <= 0)
            cancel_timed_poll();
        if (ready == -4)
            continue;
        if (ready < 0)
            fail("broker ppoll", -ready);
        if ((input >= 0 || ahead) && p[clients].revents && desktop)
            read_key(0, input >= 0);
        else if (input >= 0 && p[clients].revents) {
            Channel *c = &channels[input];
            long done = transfer(Read, 0, c->pending.data, c->pending.n);
            if (done < 0)
                fail("host input", -done);
            c->pending.n = done;
            respond(c);
        }
        for (unsigned i = 0; i < clients; i++)
            if (p[i].revents) {
                Channel *c = &channels[i];
                if (packet(Read, c->request[0], &c->pending, 0))
                    handle_request(i);
                else {
                    int status = 0;
                    cancel_timed_poll();
                    // The LP64 Linux rusage starts with two timeval pairs.
                    long usage[32] = {0};
                    if (sys(Wait4, c->pid, (long)&status, 0, (long)usage, 0) != c->pid)
                        fail("worker wait", i);
                    if (install_usage)
                        report_install_usage(i, status, usage);
                    // Only the installer owns the other pipe ends. Never
                    // wait for the decoder while that worker can still run.
                    if (i == 1 && zip_pid)
                        finish_zip();
                    if (status & 127)
                        fail("worker death", status);
                    c->finished_at = utc_filetime();
                    c->user_time = (u64)usage[0] * 10000000ul + (u64)usage[1] * 10;
                    c->kernel_time = (u64)usage[2] * 10000000ul + (u64)usage[3] * 10;
                    result[i] = status >> 8;
                    complete_notification(i);
                    if (notification.source == i + 1)
                        notification.source = notification.target = notification.issued = 0;
                    if (program_worker(i))
                        program_disconnect(i, &result[i]);
                    else {
                        if (i == 1)
                            cancel_program();
                        service_disconnect(i);
                    }
                    net_release(i);
                    if (capture_owner == i + 1)
                        capture_owner = 0;
                    retire_window(i, 1);
                    log_disconnect(i);
                    release_all(i);
                    announce_clipboard();
                    child_disconnect(i, result[i]);
                    device_disconnect(i, result[i]);
                    c->pid = 0;
                    c->pending.op = 0;
                    remaining--;
                }
            }
    }
    stop_verifier();
    state_save();
    if (install_usage && service_cache.bytes) {
        UsageLine line = {0};
        usage_text(&line, "inchiki: archive broker");
        usage_clock(&line);
    }
    // A loader or interpreter error is distinct from ExitProcess(255).
    // A peer's nonzero exit status must not mask an execution failure.
    if (worker_failed)
        quit(255);
    // Preserve command-line order even when another PE exits first.
    // A launched child reports its exit code to its parent separately.
    for (unsigned i = 0; i < clients; i++)
        if (result[i] || child_mode)
            quit(result[i]);
    quit(0);
}
static unsigned isolate(unsigned count, long (*allocate_worker)(unsigned),
                        void (*prepare_broker)(void)) {
    if (!count || count > Clients || (count > ClientLimit &&
        (!start_installed || !split_network || !headless || !install_catalog ||
         !assigned_package[0] || !install_slices || !program_worker(count - 1))))
        fail("invalid process count", count);
    if (!close_extra_files())
        fail("close_range before sandbox", 0);
    // Inherited sockets would bypass a socket-creation ban via read/write.
    for (int fd = 0; fd < 3; fd++) {
        u8 stat[256];
        if (call(StatFd, fd, stat, 0))
            fail("missing stdio", fd);
        unsigned off = Audit == 0xc000003e ? 24 : 16;
        int type = stat[off + 1] & 0xf0;
        standard_type[fd] = type == 0x10 ? 3 : type == 0x20 ? 2 : 1;
        if (fd == 0)
            input_pipe = type == 0x10;
        if (type != 0x10 && type != 0x20 && type != 0x80)
            fail("unsafe stdio", fd);
    }
    // Cap CPU seconds per process. Guest memory is further bounded by the VM.
    if (!cap_resource(0, (install_slices || program_slices) ? 1 : interactive ? 30 : 2) ||
        !cap_resource(9, 32ul << 20))
        fail("resource limits", 0);
    program_issued = !!program_slices;
    session_start = monotonic();
    // All local system objects have one creation time, including the
    // addresses observed by both client workers and Windows services.
    machine_epoch = utc_filetime();
    long owner = call(HostPid, 0, 0, 0);
    clients = count;
    for (unsigned i = 0; i < count; i++) {
        Channel *c = &channels[i];
        c->budget = (Allowance){.left = PipeBurst};
        if (call(Pipe2, c->request, 0, 0) || call(Pipe2, c->reply, 0, 0) || c->request[0] < 3)
            fail("session pipes", 0);
    }
    for (unsigned i = 0; i < count; i++) {
        if (service_cache.bytes && i == 1)
            start_zip(owner, allocate_worker);
        if (service_cache.bytes && (i == 1 || job_worker(i) || program_worker(i))) {
            delivery_size[i] = program_worker(i) || job_worker(i) ? ArchiveChunk : VolumeBytes;
            long p = sys(Map, 0, delivery_size[i], 3, 0x21, -1);
            if (p <= 0)
                fail("installer delivery mapping", -p);
            delivery[i] = (u8 *)p;
            if (i == 1) {
                p = allocate_poll_permission();
                if (p <= 0)
                    fail("installer wake flag", -p);
                p = sys(Map, 0, SubmitSize, 3, 0x21, -1);
                if (p <= 0)
                    fail("installer submission mapping", -p);
                submission = (u8 *)p;
                submission_size = SubmitSize;
            }
        }
        long pid = sys(Clone, 17, 0, 0, 0, 0);
        if (pid < 0)
            fail("clone", -pid);
        if (pid) {
            if (zip_peer)
                detach_zip();
            channels[i].pid = pid;
            channels[i].thread_mask = channels[i].thread_total = 1;
            continue;
        }
        // The broker can reject startup and exit before this child runs.
        // Until the worker owns a diagnostic pipe, fd 2 is unverified and
        // may refer to the private state. Match the verifier's silent exit.
        if (!bind_parent(owner) || call(Prctl, 3, 0, 0))
            quit(255);
        for (int fd = 0; fd < 3; fd++)
            if (call(Close, fd, 0, 0))
                quit(255);
        requests[1] = channels[i].request[1];
        replies[0] = channels[i].reply[0];
        worker = 1;
        own_delivery(i);
        for (unsigned j = 0; j < count; j++) {
            call(Close, channels[j].request[0], 0, 0);
            call(Close, channels[j].reply[1], 0, 0);
            if (i != j) {
                call(Close, channels[j].request[1], 0, 0);
                call(Close, channels[j].reply[0], 0, 0);
            }
        }
        long allocation_error = allocate_worker ? allocate_worker(i) : 0;
        restrict_syscalls();
        if (zip_peer && (i != 1 || !submission || !zip_output || !poll_permission ||
                         call(ProtectDelivery, poll_permission, sizeof *poll_permission, 3) != -1 ||
                         call(ProtectDelivery, zip_output, sizeof *zip_output, 3) != -1))
            quit(255);
        u8 greeting[9 + 2 * NameUnits];
        if (!exact(Read, replies[0], greeting, sizeof greeting))
            quit(255);
        volume_serial = decode(greeting, 8);
        for (unsigned j = 0; j < NameUnits; ++j)
            session_path_folder.ch[j] = decode(greeting + 8 + 2 * j, 2);
        if (session_path_folder.ch[0] && !valid_path_folder(&session_path_folder))
            fail("invalid broker environment", 0);
        u8 ready = greeting[sizeof greeting - 1];
        if (ready == '-' &&
            ((service_mode && i == 1) || job_worker(i) || program_worker(i) || (child_mode && i)))
            quit(0);
        if (ready != '!' || !(u32)volume_serial)
            fail("broker handshake", 0);
        // Consume the start signal before reporting a worker failure. Otherwise
        // the parent may write to a closed pipe and lose the diagnostic.
        if (allocation_error)
            fail("worker mapping", allocation_error);
        return i;
    }
    if (submission && call(ProtectDelivery, submission, submission_size, 1))
        fail("read-only submission", 0);
    if (prepare_broker)
        prepare_broker();
    broker();
}
