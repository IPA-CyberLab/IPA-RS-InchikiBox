// The broker derives owner from the requesting pipe. Neither handles nor
// names are Linux descriptors or paths. No guest memory is accessed here.
enum {
    Clients = 2,
    FileCount = 8,
    FileBytes = 4096,
    NameUnits = 64,
    OpenCount = 64,
    FirstFile = 16,
    EventCount = 16,
    Input = 1,
    Output,
    ErrorOutput,
    Diagnostic,
    Timestamp,
    FileTimeNow,
    WaitBatch,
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
    CloseObject,
    ReadDisk,
    WriteDisk,
    FlushDisk,
    SeekDisk,
    SizeDisk,
    EndDisk,
    TypeDisk,
    AttributesDisk,
    DeleteDisk,
    MoveDisk,
    CopyDisk,
    OpenEvent,
    Signal,
    Reset,
    Wait,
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
    DeleteKey,
    CloseKey,
    SetValue,
    QueryValue,
    DeleteValue,
    FlushKey,
    Rectangle,
    PaintText,
    MeasureText,
    Pixel,
    Present,
    Key,
    Chunk = 256
};
typedef struct {
    u32 op, n;
    u64 value;
    u32 a, b, c, error;
    u8 data[FileBytes];
} Message;
#include "clipboard.h"
typedef struct {
    u16 ch[NameUnits];
} Name;
typedef struct {
    Name name;
    u8 bytes[FileBytes];
    u32 length, pending;
} MemoryFile;
typedef struct {
    Name name;
    unsigned refs;
    int manual, signaled;
} Event;
typedef struct {
    MemoryFile *file;
    Event *event;
    u64 cursor;
    u32 rights, share;
} Handle;
static MemoryFile files[FileCount];
static int state_dirty;
static unsigned file_count, opens[Clients];
static Handle handles[Clients][OpenCount];
static Event events[EventCount];
static Event *waiting[Clients];
static u64 deadline[Clients];

static int same_name(const Name *a, const Name *b) {
    for (unsigned i = 0; i < NameUnits; i++) {
        if (a->ch[i] != b->ch[i])
            return 0;
        if (!a->ch[i])
            return 1;
    }
    return 0;
}
#include "registry.h"
// Deliberately limited BMP repertoire. Event names are case sensitive.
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
static Handle *lookup(unsigned owner, u64 h) {
    if (h < FirstFile || h % 4 || (h - FirstFile) / 4 >= opens[owner])
        return 0;
    Handle *o = &handles[owner][(h - FirstFile) / 4];
    return o->file || o->event ? o : 0;
}
#include "disk.h"
static void release(Handle *o) {
    MemoryFile *file = o->file;
    if (o->event)
        o->event->refs--;
    o->file = 0;
    o->event = 0;
    if (file && file->pending && !disk_open(file))
        remove_disk(file);
}
static void release_all(unsigned owner) {
    registry_release(owner);
    clip_release(owner);
    waiting[owner] = 0;
    for (unsigned i = 0; i < opens[owner]; i++)
        release(&handles[owner][i]);
}
static u32 open_disk(Handle *o, Name *name, Message *msg) {
    u32 rights = msg->a, share = msg->b, mode = msg->c;
    if (rights > 7 || share > 7 || mode < 1 || mode > 5)
        return 87;
    if ((mode == 2 || mode == 5) && !(rights & 2))
        return 5;
    unsigned i = 0;
    while (i < file_count && !same_name(&files[i].name, name))
        i++;
    int exists = i < file_count;
    if (!exists && (mode == 3 || mode == 5))
        return 2;
    if (i == FileCount)
        return 112;
    MemoryFile *f = &files[i];
    if (exists && f->pending)
        return 5;
    if (exists && mode == 1)
        return 80;
    // Both directions must pass before any side effect, including truncation.
    for (unsigned p = 0; p < Clients; p++)
        for (unsigned j = 0; j < opens[p]; j++) {
            Handle *other = &handles[p][j];
            if (other->file == f && ((rights & ~other->share) || (other->rights & ~share)))
                return 32;
        }
    if (!exists) {
        memset(f, 0, sizeof *f);
        f->name = *name;
        file_count++;
        state_dirty = 1;
    }
    if (mode == 2 || mode == 5) {
        f->length = 0;
        state_dirty = 1;
    }
    if (mode == 2 || mode == 4)
        msg->error = exists ? 183 : 0;
    o->file = f;
    o->rights = rights;
    o->share = share;
    return 0;
}
static u32 open_event(Handle *o, Name *name, Message *msg) {
    Event *free = 0;
    for (unsigned i = 0; i < EventCount; i++) {
        Event *e = &events[i];
        if (!e->refs)
            free = e;
        else if (msg->n && same_name(name, &e->name)) {
            e->refs++;
            o->event = e;
            msg->error = 183;
            return 0;
        }
    }
    if (!free)
        return 8;
    *free = (Event){*name, 1, !!msg->a, !!msg->b};
    o->event = free;
    msg->error = 0;
    return 0;
}
static void object_open(unsigned owner, Message *msg) {
    Name name = {0};
    int disk = msg->op == OpenDisk;
    msg->value = disk ? ~0ul : 0;
    u32 err = 0;
    if ((disk || msg->n) && !parse_name(&name, msg, disk))
        err = 123;
    else if (opens[owner] == OpenCount)
        err = 4;
    else {
        Handle *o = &handles[owner][opens[owner]];
        err = disk ? open_disk(o, &name, msg) : open_event(o, &name, msg);
    }
    if (err)
        msg->error = err;
    else
        msg->value = FirstFile + 4 * opens[owner]++;
    msg->n = 0;
}
static void disk_io(Handle *o, Message *msg) {
    int reading = msg->op == ReadDisk;
    u32 n = msg->n;
    msg->n = msg->value = 0;
    if (!o || !o->file) {
        msg->error = 6;
        return;
    }
    if (!(o->rights & (reading ? 1 : 2))) {
        msg->error = 5;
        return;
    }
    MemoryFile *f = o->file;
    u64 pos = o->cursor;
    if (reading) {
        unsigned remaining = pos < f->length ? f->length - pos : 0;
        if (n > remaining)
            n = remaining;
        for (unsigned i = 0; i < n; i++)
            msg->data[i] = f->bytes[pos + i];
    } else if (n) {
        if (pos > FileBytes || n > FileBytes - pos) {
            msg->error = 112;
            return;
        }
        while (f->length < pos)
            f->bytes[f->length++] = 0;
        for (unsigned i = 0; i < n; i++)
            f->bytes[pos + i] = msg->data[i];
        if (pos + n > f->length)
            f->length = pos + n;
        state_dirty = 1;
    }
    o->cursor += n;
    msg->n = n;
    msg->value = 1;
}
static int consume(Event *e) {
    if (!e->signaled)
        return 0;
    if (!e->manual)
        e->signaled = 0;
    return 1;
}
// Returns zero only when reply delivery is deferred to the broker wait loop.
static int object_request(unsigned owner, Message *msg, u64 now) {
    if (msg->op >= CreateKey && msg->op <= FlushKey) {
        msg->value = registry_operation(owner, msg);
        return 1;
    }
    if (msg->op >= ClipOpen && msg->op <= ClipWindowGone) {
        u32 status = clip_request(owner, msg);
        if (status)
            msg->error = status;
        return 1;
    }
    if (msg->op == OpenDisk || msg->op == OpenEvent) {
        object_open(owner, msg);
        return 1;
    }
    if (msg->op >= AttributesDisk && msg->op <= CopyDisk) {
        disk_names(msg);
        return 1;
    }
    Handle *o = lookup(owner, msg->value);
    if (msg->op >= SeekDisk && msg->op <= TypeDisk) {
        disk_position(o, msg);
        return 1;
    }
    if (msg->op == ReadDisk || msg->op == WriteDisk) {
        disk_io(o, msg);
        return 1;
    }
    msg->value = 0;
    msg->n = 0;
    if (msg->op == FlushDisk) {
        if (!o || !o->file)
            msg->error = 6;
        else if (!(o->rights & 2))
            msg->error = 5;
        else
            msg->value = 1;
    } else if (o && msg->op == CloseObject) {
        release(o);
        msg->value = 1;
    } else if (!o || !o->event) {
        msg->error = 6;
        if (msg->op == Wait)
            msg->value = 0xffffffffu;
    } else if (msg->op == Wait) {
        if (!consume(o->event)) {
            if (!msg->a)
                msg->value = 258;
            else {
                waiting[owner] = o->event;
                deadline[owner] = msg->a == 0xffffffffu ? ~0ul : now + msg->a * 1000000ul;
                return 0;
            }
        }
    } else {
        o->event->signaled = msg->op == Signal;
        msg->value = 1;
    }
    return 1;
}
