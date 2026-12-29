#include "encoding.h"
// Named pipes live entirely inside a session. A handle belongs to one
// broker channel. No descriptor, pathname or buffer is shared with Linux.
enum {
    PipeLimit = 8,
    PipeMessages = 64,
    RequestLimit = 16,
    PipeListening = 1,
    PipeConnected,
    PipeClosing,
    PipeIdle,
    PipeNoWait = 1,
    PipeReadMessage = 2,
    PipeMessage = 4,
    PipeLocal = 8,
    PipeDeferred = 0x70697065
};
// The lower half of a broker notice selects the next result to collect.
// The upper half pins NT requests whose status will be written on dequeue.
_Static_assert(RequestLimit == 16, "notice layout");
enum { RequestMask = (1u << RequestLimit) - 1 };
#define PIPE_WAIT_BASE 0xfffffffff1000000ul
typedef struct {
    u8 data[FileBytes];
    u16 lengths[PipeMessages];
    unsigned bytes, messages;
} PipeQueue;
typedef struct NamedPipe {
    Name name;
    u32 refs[2]; // server, client. Inherited handles refer to the same end.
    u32 pid[2], mode[2], out[2], direction, type, max, timeout, state, serial;
    PipeQueue incoming[2];
} NamedPipe;
// A blocked operation retains a copy of its bounded request. No guest
// addresses are accepted. Completion is collected exactly once by retrying
// the API gate on the sleeping guest thread.
typedef struct {
    Message operation;
    u32 serial, done;
} PipeWait;
typedef struct {
    PipeWait wait;
    FileCursor *endpoint;
    SyncObject *event;
    struct IoPort *destination;
    u64 order;
    u32 thread, status, queued_status, native_slot;
} PendingPipe;
// Per-process reference to this station's pipe namespace. Acquired on
// first successful anonymous allocation. It is internal, never inherited,
// and starting at the last cursor avoids rescanning busy slots each time.
typedef struct {
    NamedPipe *slots;
    unsigned next;
} PipeDirectory;
#include "porttypes.h"
typedef struct {
    // Completion queues belong to the broker. Allocate them together
    // with pending I/O after clone, never in a guest's address space.
    IoPort ports[Clients][PortSlots];
    NamedPipe instances[PipeLimit], tombstone;
    PipeDirectory anonymous[Clients];
    PipeWait waits[Clients][ThreadLimit];
    PendingPipe pending[Clients][RequestLimit];
    u32 active[Clients], ready[Clients], held[Clients];
    u64 sequence;
} PipeStore;
static PipeStore *pipe_store;

// Anonymous endpoints share the pipe engine, but have no discoverable name.
// The read and write handles are allocated together or not at all.
static u32 anonymous_pipe(unsigned owner, Message *m) {
    if (m->n || m->a > FileBytes)
        return 50;
    unsigned reader = free_slot(owner, OpenCount), writer = free_slot(owner, reader);
    if (reader == OpenCount || writer == OpenCount)
        return 4;
    PipeDirectory dir = pipe_store->anonymous[owner];
    if (!dir.slots)
        dir.slots = pipe_store->instances;
    for (unsigned i = 0; i < PipeLimit; i++) {
        NamedPipe *p = dir.slots + dir.next;
        dir.next = (dir.next + 1) % PipeLimit;
        if (p->state)
            continue;
        pipe_store->anonymous[owner] = dir;
        *p = (NamedPipe){.refs = {1, 1},
                         .pid = {guest_pid(owner), guest_pid(owner)},
                         .out = {0, m->a ? m->a : FileBytes},
                         .direction = 1,
                         .max = 1,
                         .state = PipeConnected,
                         .serial = 1};
        handles[owner][reader] = (Handle){.pipe = p, .rights = 1, .flags = m->inherit};
        handles[owner][writer] = (Handle){.pipe = p, .rights = 2, .side = 1, .flags = m->inherit};
        m->a = issue_handle(owner, reader);
        m->b = issue_handle(owner, writer);
        m->value = 1;
        return 0;
    }
    return 8;
}

static int pipe_path(const Message *m) {
    const char prefix[] = "\\\\.\\pipe\\";
    if (m->n < 2 * (sizeof prefix - 1))
        return 0;
    for (unsigned i = 0; i < sizeof prefix - 1; i++) {
        u32 ch = decode(m->data + 2 * i, 2);
        if (ch >= 'A' && ch <= 'Z')
            ch += 32;
        if (ch != (u8)prefix[i])
            return 0;
    }
    return 1;
}
// A single endpoint chosen by the launcher. This models only one local
// service and one controller, not the Windows token or ACL rules in general.
static Name service_pipe, service_pipe_owner;
static int configure_service_pipe(const char *pair) {
    if (service_pipe.ch[0])
        return 0;
    Name name = {u"protectedprefix\\administrators\\"}, owner = {0};
    unsigned p = 0, count = 0, segment = 0;
    while (name.ch[p])
        p++;
    for (unsigned i = 0; pair[i]; ++i) {
        // NameUnits includes the terminating zero. NewPipe carries the
        // nine-character device prefix as well as this relative name.
        if (p >= NameUnits - 10)
            return 0;
        unsigned c = (u8)pair[i];
        if (c == '/' && !segment && count) {
            segment = 1;
            count = 0;
            name.ch[p++] = '\\';
            continue;
        }
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return 0;
        name.ch[p++] = c;
        if (!segment)
            owner.ch[count] = c;
        count++;
    }
    if (!segment || !count)
        return 0;
    service_pipe = name;
    service_pipe_owner = owner;
    return 1;
}
static int authorized_pipe_name(const Name *name) {
    return service_pipe.ch[0] && same_name(name, &service_pipe);
}
static int match_service_pipe(const u8 *data, unsigned n) {
    if (!service_pipe.ch[0] || (n & 1) || n >= 2 * NameUnits)
        return 0;
    for (unsigned i = 0; i < n / 2; ++i) {
        unsigned c = decode(data + 2 * i, 2);
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (!c || c != service_pipe.ch[i])
            return 0;
    }
    return !service_pipe.ch[n / 2];
}
static int pipe_name(const Message *m, Name *name, unsigned trailer) {
    if (!pipe_path(m) || m->n <= 18 + trailer || m->n > FileBytes)
        return 0;
    if (match_service_pipe(m->data + 18, m->n - 18 - trailer)) {
        *name = service_pipe;
        return 1;
    }
    if (!parse_units(name, m->data + 18, m->n - 18 - trailer, 0))
        return 0;
    for (unsigned i = 0; name->ch[i]; i++)
        if (name->ch[i] >= 'A' && name->ch[i] <= 'Z')
            name->ch[i] += 32;
    return 1;
}
static void pipe_close(Handle *o) {
    NamedPipe *p = o->pipe;
    o->pipe = 0;
    if (p == &pipe_store->tombstone)
        return;
    unsigned side = o->side;
    if (--p->refs[side])
        return;
    if (p->refs[1 - side])
        p->state = PipeClosing;
    else
        p->state = 0;
}
static u32 create_pipe(unsigned owner, Message *m) {
    Name name = {0};
    u32 direction = m->a & 3, type = m->b & (PipeMessage | PipeLocal);
    if (!pipe_name(m, &name, 4))
        return 123;
    if (authorized_pipe_name(&name) && (owner != 2 || m->inherit))
        return 5;
    if (!direction || !m->c || m->c > 255 || ((m->b & PipeReadMessage) && !(type & PipeMessage)))
        return 87;
    if ((m->a & ~0x40080003u) || (m->b & ~15u) || (u32)m->value > FileBytes ||
        (m->value >> 32) > FileBytes)
        return 50;
    unsigned index = free_slot(owner, OpenCount);
    if (index == OpenCount)
        return 4;
    u32 timeout = decode(m->data + m->n - 4, 4);
    if (!timeout)
        timeout = 50;
    NamedPipe *slot = 0;
    unsigned count = 0;
    for (unsigned i = 0; i < PipeLimit; i++) {
        NamedPipe *p = pipe_store->instances + i;
        if (!p->state)
            slot = p;
        else if (same_name(&p->name, &name)) {
            if ((m->a & 0x80000) || p->direction != direction || p->max != m->c ||
                p->type != type || p->timeout != timeout)
                return 5;
            count++;
        }
    }
    if (count >= m->c)
        return 231;
    if (!slot)
        return 8;
    Handle *o = &handles[owner][index];
    int async = !!(m->a & 0x40000000u);
    FileCursor *cursor = async ? free_cursor() : 0;
    if (async && (!cursor || m->inherit))
        return m->inherit ? 50 : 4;
    if (async)
        *cursor = (FileCursor){.refs = 1, .overlapped = 1};
    *slot = (NamedPipe){.name = name,
                        .refs = {1, 0},
                        .pid = {guest_pid(owner), 0},
                        .mode = {m->b & 3u, 0},
                        .out = {(u32)m->value, (u32)(m->value >> 32)},
                        .direction = direction,
                        .type = type,
                        .max = m->c,
                        .timeout = timeout,
                        .state = PipeListening};
    *o = (Handle){.pipe = slot,
                  .rights = direction,
                  .flags = m->inherit,
                  .cursor = cursor,
                  .granted = 0x100000};
    m->value = issue_handle(owner, index);
    m->n = 0;
    return 0;
}
static u32 open_pipe(unsigned owner, Message *m, u32 *ms) {
    Name name = {0};
    if (!pipe_name(m, &name, 0))
        return 123;
    if (authorized_pipe_name(&name) && (owner || m->inherit))
        return 5;
    int wait = m->op == AwaitPipe;
    if (!wait && ((m->c & ~OverlappedOpen) != 3 || m->b || !m->a || m->a > 3))
        return 87;
    unsigned timeout = 0;
    for (unsigned i = 0; i < PipeLimit; i++) {
        NamedPipe *p = pipe_store->instances + i;
        if (!p->state || !same_name(&name, &p->name))
            continue;
        timeout = p->timeout;
        if (p->state != PipeListening)
            continue;
        if (wait) {
            m->value = 1;
            m->n = 0;
            return 0;
        }
        if (((m->a & 1) && !(p->direction & 2)) || ((m->a & 2) && !(p->direction & 1)))
            return 5;
        unsigned index = free_slot(owner, OpenCount);
        if (index == OpenCount)
            return 4;
        Handle *o = &handles[owner][index];
        int async = !!(m->c & OverlappedOpen);
        FileCursor *cursor = async ? free_cursor() : 0;
        if (async && (!cursor || m->inherit))
            return m->inherit ? 50 : 4;
        if (async)
            *cursor = (FileCursor){.refs = 1, .overlapped = 1};
        *o = (Handle){.pipe = p,
                      .rights = m->a,
                      .side = 1,
                      .flags = m->inherit,
                      .cursor = cursor,
                      .granted = 0x100000};
        p->refs[1] = 1;
        p->mode[1] = 0;
        p->pid[1] = guest_pid(owner);
        p->serial++;
        p->state = PipeConnected;
        m->value = issue_handle(owner, index);
        m->n = 0;
        return 0;
    }
    if (!timeout)
        return 2;
    if (!wait)
        return 231;
    *ms = m->a ? m->a : timeout;
    return PipeDeferred;
}
// A byte read can cross message boundaries. A short message read has a
// side effect despite returning FALSE and ERROR_MORE_DATA.
static void pipe_consume(PipeQueue *q, unsigned n, int messages) {
    if (messages) {
        unsigned i = 0, pending = n;
        while (i < q->messages && q->lengths[i] <= pending) {
            pending -= q->lengths[i++];
            if (!pending)
                break;
        }
        if (pending)
            q->lengths[i] -= pending;
        q->messages -= i;
        memmove(q->lengths, q->lengths + i, 2 * q->messages);
    }
    q->bytes -= n;
    memmove(q->data, q->data + n, q->bytes);
}
static u32 pipe_io(NamedPipe *p, const Handle *h, Message *m) {
    unsigned side = h->side;
    int reading = m->op == ReadDisk || m->op == PipePeek;
    int peek = m->op == PipePeek;
    int message = !!(p->type & PipeMessage);
    int nowait = p->mode[side] & PipeNoWait;
    if (!(h->rights & (reading ? 1 : 2)))
        return 5;
    if (p->state == PipeIdle)
        return 233;
    if (p->state == PipeListening)
        return 536;
    PipeQueue *q = &p->incoming[reading ? side : 1 - side];
    unsigned n = m->n;
    if (reading) {
        int one = message && (peek || (p->mode[side] & PipeReadMessage));
        if (!q->bytes && !q->messages) {
            if (p->state == PipeClosing)
                return 109;
            if (!peek && n)
                return nowait ? 232 : PipeDeferred;
        }
        unsigned available = one && q->messages ? q->lengths[0] : q->bytes;
        if (n > available)
            n = available;
        memcpy(m->data, q->data, n);
        if (peek) {
            m->a = q->bytes;
            m->b = one ? available - n : 0;
        } else
            pipe_consume(q, n, message);
        if (!peek && one && n < available) {
            m->value = 0;
            m->n = n;
            m->error = 234;
            return 0;
        }
    } else {
        if (p->state == PipeClosing)
            return 232;
        if (m->op == FlushDisk) {
            if (q->bytes || q->messages)
                return PipeDeferred;
            n = 0;
        } else {
            unsigned space = FileBytes - q->bytes;
            if (n > space || (message && q->messages == PipeMessages)) {
                if (!nowait)
                    return PipeDeferred;
                if (message) {
                    m->n = 0;
                    m->value = 1;
                    return 0;
                }
                n = space;
            }
            if (message)
                q->lengths[q->messages++] = n;
            memcpy(q->data + q->bytes, m->data, n);
            q->bytes += n;
        }
    }
    m->value = 1;
    m->n = n;
    return 0;
}
static u32 pipe_step(unsigned owner, Message *m, u32 *ms, const PipeWait *retry) {
    if (m->op == AnonymousPipe)
        return anonymous_pipe(owner, m);
    if (m->op == NewPipe)
        return create_pipe(owner, m);
    if (m->op == OpenDisk || m->op == AwaitPipe)
        return open_pipe(owner, m, ms);
    Handle *o = lookup(owner, m->value);
    if (!o || !o->pipe)
        return 6;
    NamedPipe *p = o->pipe;
    if (m->op == TypeDisk) {
        m->a = 3;
        m->value = 1;
        m->n = 0;
        return 0;
    }
    if (p == &pipe_store->tombstone)
        return 233;
    unsigned side = o->side;
    if (!p->name.ch[0] && (m->op == ListenPipe || m->op == DisconnectPipe))
        return 50;
    if (m->op == ListenPipe) {
        if (side)
            return 5;
        if (retry && retry->serial != p->serial) {
            m->value = 1;
            m->n = 0;
            return 0;
        }
        if (p->state == PipeClosing)
            return 232;
        if (p->state == PipeConnected)
            return 535;
        unsigned old = p->state;
        p->state = PipeListening;
        if (!(p->mode[0] & PipeNoWait))
            return PipeDeferred;
        if (old == PipeListening)
            return 536;
    } else if (m->op == DisconnectPipe) {
        if (side)
            return 5;
        if (p->state == PipeIdle)
            return 233;
        for (unsigned i = 0; i < Clients; i++)
            for (unsigned j = 0; j < opens[i]; j++) {
                Handle *client = &handles[i][j];
                if (client->side && client->pipe == p)
                    client->pipe = &pipe_store->tombstone;
            }
        p->refs[1] = 0;
        p->state = PipeIdle;
        memset(p->incoming, 0, sizeof p->incoming);
    } else if (m->op == PipeInfo) {
        m->a = p->type | !side;
        m->b = o->rights & 2 ? p->out[side] : 0;
        m->c = o->rights & 1 ? p->out[1 - side] : 0;
        m->value = p->max;
        m->n = 0;
        return 0;
    } else if (m->op == PipePeer) {
        if (m->a != side)
            return 5;
        if (!p->pid[1 - side])
            return 233;
        m->a = p->pid[1 - side];
    } else if (m->op == PipeState) {
        m->a = p->mode[side];
        m->b = 1;
        if (p->name.ch[0])
            for (unsigned i = 0; i < PipeLimit; i++)
                if (pipe_store->instances + i != p && pipe_store->instances[i].state &&
                    same_name(&pipe_store->instances[i].name, &p->name))
                    m->b++;
    } else if (m->op == PipeMode) {
        if (m->a > 3 || ((m->a & PipeReadMessage) && !(p->type & PipeMessage)))
            return 87;
        p->mode[side] = m->a;
    } else {
        if (retry && retry->serial != p->serial)
            return 233;
        return pipe_io(p, o, m);
    }
    m->value = 1;
    m->n = 0;
    return 0;
}
static void pipe_failure(Message *m, u32 error) {
    m->n = 0;
    m->value = (m->op == NewPipe || m->op == OpenDisk) ? ~0ul : 0;
    m->error = error;
    m->a = 0;
}
static int pipe_async(u32 op) {
    return op == AwaitPipe || op == ListenPipe || op == ReadDisk || op == WriteDisk ||
           op == FlushDisk;
}
static int pipe_request(unsigned owner, Message *m) {
    int async = pipe_async(m->op);
    PipeWait *wait =
        pipe_store && async && m->c < ThreadLimit ? &pipe_store->waits[owner][m->c] : 0;
    if (wait && wait->operation.op && wait->done && wait->operation.op == m->op) {
        *m = wait->operation;
        wait->operation.op = wait->done = 0;
        return 1;
    }
    Handle *o = lookup(owner, m->value);
    int transfer =
        m->op == ReadDisk || m->op == WriteDisk || m->op == FlushDisk || m->op == TypeDisk;
    if (!(m->op >= NewPipe && m->op <= PipePeer) &&
        !(m->op == OpenDisk && !m->value && (m->c & ~OverlappedOpen) <= 5 && pipe_path(m)) &&
        !(transfer && o && o->pipe))
        return 0;
    if (o && o->pipe && o->cursor &&
        (m->op == ReadDisk || m->op == WriteDisk || m->op == ListenPipe)) {
        pipe_failure(m, 87);
        return 1;
    }
    if (m->inherit > 1 || m->n > FileBytes || (async && (!wait || wait->operation.op))) {
        pipe_failure(m, 87);
        return 1;
    }
    u32 ms = 0xffffffffu;
    u32 status = pipe_step(owner, m, &ms, 0);
    if (status == PipeDeferred) {
        if (!wait) {
            pipe_failure(m, 87);
            return 1;
        }
        wait->operation = *m;
        wait->serial = o && o->pipe ? o->pipe->serial : 0;
        m->a = PipeDeferred;
        m->n = m->value = 0;
        m->b = ms;
    } else if (status)
        pipe_failure(m, status);
    return 1;
}
static int pipe_resume(unsigned owner, unsigned slot, int expired) {
    PipeWait *wait = &pipe_store->waits[owner][slot];
    Message *m = &wait->operation;
    if (!m->op)
        return -1;
    if (wait->done)
        return 1;
    u32 ms = 0;
    u32 status = pipe_step(owner, m, &ms, wait);
    if (status == PipeDeferred) {
        if (!expired)
            return 0;
        status = 121;
    }
    if (status)
        pipe_failure(m, status);
    wait->done = 1;
    return 1;
}
