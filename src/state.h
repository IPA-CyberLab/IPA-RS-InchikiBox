// One explicitly provisioned, single-owner volume. Only the broker opens it,
// after all clones. Guest paths, object addresses and handles never appear
// in host system calls. Numbers in this file format are little endian.
#include "encoding.h"
#include "statescope.h"
enum {
    Pread = Audit == 0xc000003e ? 17 : 67,
    Pwrite = Audit == 0xc000003e ? 18 : 68,
    DataSync = Audit == 0xc000003e ? 75 : 83,
    FileLock = Audit == 0xc000003e ? 73 : 32,
    Owner = Audit == 0xc000003e ? 107 : 175,
    StateNoFollow = Audit == 0xc000003e ? 0x20000 : 0x8000,
    StateOverhead = 64 * 1024,
    PrefixBytes = 32
};
// The two slots have identical capacity. The original 128 KiB slots
// and signature are unchanged for the default 64 KiB data quota.
#define SlotBytes (volume_capacity + StateOverhead)
#define StateBytes (SlotBytes * 2u)
static u8 state_magic[8] = {'I', 'B', 'S', 'T', 'A', 'T', 'E', 1};
// A tagged image uses a distinct signature and two identical scope
// records. Reject a wrong assignment before loading any saved object.
// This protects against volume mix-ups, not a malicious storage provider.
static u8 state_scope[ScopeBytes];
static int set_state_scope(const char *scope) {
    if (state_scope[0] || !valid_scope(scope))
        return 0;
    for (unsigned i = 0; scope[i]; i++)
        state_scope[i] = scope[i];
    return 1;
}
static unsigned state_prefix(void) {
    return PrefixBytes + (state_scope[0] ? ScopeBytes : 0);
}
static void check_scope(const u8 *p, unsigned slot) {
    if (decode(p, 8) != decode(state_magic, 8))
        fail("state signature or version", slot);
    if (state_scope[0])
        for (unsigned j = 0; j < ScopeBytes; j++)
            if (p[PrefixBytes + j] != state_scope[j])
                fail("state scope mismatch", slot);
}
static const char *state_path;
static int inspect_state;
static int state_fd = -1;
static u8 *snapshot;
static u64 generation;
#include "pkgstore.h"
// Keep parent resolution inside the launcher's chosen directory chain.
// Only the trusted launch path is used. No component comes from guest I/O.
// Legacy volumes keep their existing handling of intermediate symlinks.
static long open_private_fd(const char *path, int flags) {
    enum { StateDirectory = Audit == 0xc000003e ? 0x10000 : 0x4000 };
    const int search = 0x200000 | 0x80000 | StateNoFollow | StateDirectory;
    int base = -100;
    if (*path == '/') {
        base = call(OpenAt, -100, "/", search);
        if (base < 3)
            return base;
    }
    long result = -22;
    unsigned at = 0;
    while (at < 4096) {
        while (at < 4096 && path[at] == '/')
            at++;
        char component[256];
        unsigned length = 0;
        while (at < 4096 && path[at] && path[at] != '/') {
            if (length == sizeof component - 1)
                goto finish;
            component[length++] = path[at++];
        }
        if (!length || at == 4096 || (length == 2 && component[0] == '.' && component[1] == '.'))
            break;
        component[length] = 0;
        if (!path[at]) {
            result = sys(OpenAt, base, (long)component, flags, 0600, 0);
            break;
        }
        if (length == 1 && component[0] == '.')
            continue;
        long next = call(OpenAt, base, component, search);
        if (next < 3) {
            result = next;
            break;
        }
        if (base >= 3 && call(Close, base, 0, 0))
            fail("close state directory", 0);
        base = next;
    }
finish:
    if (base >= 3 && call(Close, base, 0, 0))
        fail("close state directory", 0);
    return result;
}
// The same file can be opened twice with different descriptor numbers.
// Compare st_dev and st_ino on the open files, not textual host paths.
static void reject_state_stdio(const u8 *state) {
    for (int fd = 2; fd >= 0; --fd) {
        u8 stream[256];
        if (call(StatFd, fd, stream, 0))
            quit(255);
        if (decode(stream, 8) != decode(state, 8) || decode(stream + 8, 8) != decode(state + 8, 8))
            continue;
        if (fd == 2)
            quit(255); // Even a diagnostic would write into the volume.
        fail("state file aliases standard stream", fd);
    }
}
static void state_open(const char *path, int create) {
    // Bind both slot signatures to the launcher's choice, including
    // when a larger file has been truncated or zero-padded.
    state_magic[7] = 1;
    for (unsigned n = BaseVolume; n < volume_capacity; n *= 2)
        state_magic[7]++;
    if (state_scope[0])
        state_magic[7] |= 0x80;
    if (archive_capacity) {
        if (!state_scope[0])
            fail("package storage requires a scope", 0);
        state_magic[7] |= 0x40;
        for (unsigned n = 4 * 1024 * 1024; n < archive_capacity; n *= 2)
            state_magic[7] += 8;
        read_archive = archive_read;
    }
    // O_RDONLY for inspection, otherwise O_RDWR | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, optional O_CREAT | O_EXCL.
    int flags = (inspect_state ? 0 : 2) | StateNoFollow | 0x800 | 0x80000 | (create ? 0xc0 : 0);
    long fd = state_scope[0] ? open_private_fd(path, flags)
                             : sys(OpenAt, -100, (long)path, flags, 0600, 0);
    if (fd < 3)
        fail(create ? "cannot create new state" : "open state", -fd);
    u8 st[256];
    unsigned mode = Audit == 0xc000003e ? 24 : 16;
    if (call(StatFd, fd, st, 0))
        fail("inspect state file", 0);
    if (!create)
        reject_state_stdio(st);
    if (decode(st + mode, 4) != 0100600 ||
        decode(st + (mode == 24 ? 28 : 24), 4) != (u64)call(Owner, 0, 0, 0) ||
        decode(st + (mode == 24 ? 16 : 20), mode == 24 ? 8 : 4) != 1)
        fail("need a private owned regular state file (0600, one link)", 0);
    if (call(FileLock, fd, (inspect_state ? 1 : 2) | 4, 0))
        fail("state busy or locking unavailable", 0);
    // Read the length under the lock. A failed fstat must not look like
    // a successful inspection of a zero-byte volume in the diagnostic.
    long result = call(StatFd, fd, st, 0);
    if (result)
        fail("inspect locked state file", -result);
    u64 length = decode(st + 48, 8);
    if (length != (create ? 0 : StateBytes + archive_size()))
        fail(create ? "new state length" : "state length", length);
    state_fd = fd;
    snapshot = reserve(SlotBytes);
}
static void state_io(unsigned op, void *data, unsigned count, unsigned offset) {
    if (offset > StateBytes || count > StateBytes - offset)
        fail("state offset", offset);
    u8 *p = data;
    while (count) {
        long done = sys(op, state_fd, (long)p, count, offset, 0);
        if (done == -4)
            continue;
        if (done <= 0)
            fail("state transfer", -done);
        p += done;
        offset += done;
        count -= done;
    }
}
static void state_sync(void) {
    long r;
    do
        r = call(DataSync, state_fd, 0, 0);
    while (r == -4);
    if (r)
        fail("sync state", -r);
}
// Detect accidental damage including torn writes. This is not an authenticator.
static u32 state_crc_part(u32 crc, const u8 *p, unsigned n, unsigned offset) {
    for (unsigned i = 0; i < n; i++) {
        crc ^= (offset + i >= 20 && offset + i < 24) ? 0 : p[i];
        for (unsigned k = 0; k < 8; k++)
            crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
    }
    return crc;
}
static u32 state_crc(const u8 *p, unsigned n) {
    return ~state_crc_part(~0u, p, n, 0);
}
// With large persistent volumes keep a single private slot allocation.
// Leave the prefix intact while loading: reg_load still needs its counts.
// Nothing in this slot is mapped by a worker.
static int state_storage;
static void use_state_storage(void) {
    if (!snapshot || volume_used || state_storage)
        fail("invalid state storage", volume_used);
    volume = snapshot + state_prefix();
    state_storage = 1;
}
static unsigned state_room(void) {
    return state_storage ? SlotBytes - state_prefix() - volume_used : SlotBytes;
}
#include "regstate.h"
#include "diskstate.h"
#include "scstate.h"
#include "productstate.h"
// Preserve existing records up to 4096 bytes. A large file carries its
// full 32-bit length between its flags and path, with no inline length.
// Old readers reject that flag as a size exceeding the former capacity.
enum {
    // Two 16-bit fields, three timestamps, at most two 32-bit
    // extensions (length, archive offset). Paths exclude the NUL.
    StoredFileBase = 4 + 24,
    StoredFileExtra = 4,
    StoredFileMax = StoredFileBase + 2 * StoredFileExtra + 2 * (NameUnits - 1),
    StoredLong = 0x2000,
    StoredTimes = 0x4000,
    StoredDirectory = 0x8000,
    StoredArchive = StoredLong | StoredTimes | 1
};
_Static_assert(2 * (PrefixBytes + ScopeBytes) + IdentityHeader + 8 + ScRecordBytes + 8 +
                       ProductBytes + LinkHeader + LinkLimit + ArpRecordBytes +
                       PackageEntries * (StoredFileMax + IdentityRow) + 8 + VolumeAclBytes +
                       KeyLimit * (4 + KeyExtraBytes + 2 * NameUnits) +
                       ValueLimit * (8 + 2 * NameUnits + ValueBytes) <=
                   StateOverhead,
               "all metadata fits beside a full volume and its retained prefix");
typedef struct {
    u8 *bytes;
    unsigned length;
} StatePart;
static void state_save(void) {
    if (state_fd < 0 || !state_dirty)
        return;
    if (inspect_state)
        fail("unexpected state change during inspection", 0);
    if (generation == ~0ul)
        fail("state generation overflow", generation);
    if (file_count > PackageEntries || volume_used > volume_capacity)
        fail("state capacity", volume_used);
    // Serialize in unused space after all live data. Large bodies can
    // remain in place even when file order differs from allocation order.
    // The broker completes this synchronous operation before any edit.
    unsigned room = state_room(), inline_bytes = room > StateOverhead ? room - StateOverhead : 0;
    u8 *p = snapshot + (SlotBytes - room);
    StatePart parts[2 * PackageEntries + 1];
    unsigned first = 0, count = 0, separate = 0;
    memcpy(p, state_magic, 8);
    encode(p + 8, 8, generation + 1);
    unsigned linked = 0;
    encode(p + 28, 4, 0);
    if (state_scope[0])
        memcpy(p + PrefixBytes, state_scope, ScopeBytes);
    unsigned used = state_prefix();
    for (unsigned i = 0; i < file_count; i++) {
        const MemoryFile *f = &files[i];
        if (f->pending)
            continue; // No open handles survive a session restart.
        linked++;
        unsigned n = 0;
        while (n < NameUnits && f->name.ch[n])
            n++;
        int archived = !!f->archive;
        unsigned logical = archived ? 0 : f->length;
        unsigned extended = archived || f->length > FileBytes;
        if (archived && (f->directory || f->bytes || !f->length || f->archive - 1 > archive_used ||
                         f->length > archive_used - (f->archive - 1) || f->attributes != 0x21))
            fail("invalid package file", i);
        if (!n || n == NameUnits || logical > volume_capacity || (f->directory && f->length) ||
            StoredFileBase + StoredFileExtra * (extended + archived) + n * 2 +
                    (logical <= inline_bytes ? logical : 0) >
                room - used)
            fail("state file size", i);
        encode(p + used, 2, n);
        unsigned flags = (extended ? StoredLong : f->length) | StoredTimes |
                         (f->directory ? StoredDirectory : 0);
        encode(p + used + 2, 2, archived ? StoredArchive : flags);
        used += 4;
        if (extended) {
            encode(p + used, 4, f->length);
            used += 4;
        }
        if (archived) {
            encode(p + used, 4, f->archive);
            used += 4;
        }
        for (unsigned j = 0; j < n; j++)
            encode(p + used + 2 * j, 2, f->name.ch[j]);
        used += 2 * n;
        disk_times(p + used, f);
        used += 24;
        if (logical > inline_bytes) {
            if (logical > volume_capacity - separate)
                fail("state file payload", i);
            parts[count++] = (StatePart){p + first, used - first};
            parts[count++] = (StatePart){f->bytes, logical};
            separate += logical;
            first = used;
        } else if (logical) {
            memcpy(p + used, f->bytes, logical);
            used += logical;
            inline_bytes -= logical;
        }
    }
    encode(p + 24, 4, linked);
    used = reg_save(p, used);
    used = save_service_record(p, used);
    used = save_product_record(p, used);
    used = save_identities(p, used);
    if (used > room || separate > SlotBytes - used)
        fail("state metadata length", used);
    if (used > first)
        parts[count++] = (StatePart){p + first, used - first};
    encode(p + 16, 4, used + separate);
    unsigned total = 0;
    u32 crc = ~0u;
    for (unsigned i = 0; i < count; i++) {
        crc = state_crc_part(crc, parts[i].bytes, parts[i].length, total);
        total += parts[i].length;
    }
    if (!count || parts[0].length < state_prefix() || total != used + separate)
        fail("state serialization", total);
    encode(p + 20, 4, ~crc);
    unsigned offset = (generation & 1) * SlotBytes;
    // Invalidate the inactive copy, sync its payload, then publish the new
    // generation. On interruption the previous committed copy stays intact.
    u64 zero = 0;
    state_io(Pwrite, &zero, 8, offset + 8);
    state_sync();
    unsigned at = offset + 16;
    for (unsigned i = 0; i < count; i++) {
        unsigned skip = i ? 0 : 16, size = parts[i].length - skip;
        state_io(Pwrite, parts[i].bytes + skip, size, at);
        at += size;
    }
    state_sync();
    state_io(Pwrite, p + 8, 8, offset + 8);
    state_sync();
    generation++;
    state_dirty = 0;
}
static _Noreturn void create_state(const char *path) {
    initial_volume();
    state_open(path, 1);
    memcpy(snapshot, state_magic, 8);
    if (state_scope[0])
        memcpy(snapshot + PrefixBytes, state_scope, ScopeBytes);
    state_io(Pwrite, snapshot, SlotBytes, 0);
    state_io(Pwrite, snapshot, SlotBytes, SlotBytes);
    if (archive_capacity) {
        // Reserve a logical extent without mapping it or writing zeroes.
        u8 zero = 0;
        long n;
        do {
            n = sys(Pwrite, state_fd, (long)&zero, 1, StateBytes + archive_size() - 1, 0);
        } while (n == -4);
        if (n != 1)
            fail("provision package extent", -n);
    }
    state_dirty = 1;
    state_save();
    if (call(Close, state_fd, 0, 0))
        fail("close state", 0);
    quit(0);
}
static void state_load(void) {
    if (state_fd < 0)
        return;
    u8 *p = snapshot;
    u64 seq[2];
    for (unsigned slot = 0; slot < 2; slot++) {
        state_io(Pread, p, state_prefix(), slot * SlotBytes);
        check_scope(p, slot);
        seq[slot] = decode(p + 8, 8);
        if (seq[slot] && ((seq[slot] - 1) & 1) != slot)
            fail("state generation", slot);
    }
    unsigned slot = seq[1] > seq[0];
    generation = seq[slot];
    if (!generation || (seq[!slot] && generation - seq[!slot] != 1))
        fail("inconsistent state generations", generation);
    state_io(Pread, p, SlotBytes, slot * SlotBytes);
    check_scope(p, slot);
    unsigned used = decode(p + 16, 4);
    if (used < state_prefix() || used > SlotBytes || decode(p + 8, 8) != generation ||
        decode(p + 20, 4) != state_crc(p, used))
        fail("damaged state", slot);
    file_count = decode(p + 24, 4);
    if (file_count > entry_limit())
        fail("invalid state object count", file_count);
    unsigned pos = state_prefix();
    for (unsigned i = 0; i < file_count; i++) {
        if (used - pos < 4)
            fail("short state file record", i);
        unsigned n = decode(p + pos, 2) * 2, flags = decode(p + pos + 2, 2);
        unsigned length = flags & 0x1fff, extra = (flags & StoredTimes) ? 24 : 0;
        pos += 4;
        unsigned archived = 0, span = 0;
        if (flags == StoredArchive && archive_capacity) {
            if (used - pos < 8)
                fail("invalid package record", i);
            span = decode(p + pos, 4);
            archived = decode(p + pos + 4, 4);
            pos += 8;
            if (!archived || !span || archived - 1 >= archive_capacity ||
                span > archive_capacity - (archived - 1) || span > archive_capacity - archive_used)
                fail("invalid package extent", i);
            for (unsigned j = 0; j < i; j++) {
                const MemoryFile *other = files + j;
                if (other->archive && other->archive < archived + span &&
                    archived < other->archive + other->length)
                    fail("overlapping package extents", i);
            }
            archive_used += span;
            length = 0;
        } else if (flags & StoredLong) {
            if (flags != (StoredLong | StoredTimes) || used - pos < 4)
                fail("invalid extended record", i);
            length = decode(p + pos, 4);
            pos += 4;
            if (length <= FileBytes)
                fail("noncanonical extended record", i);
        } else if (length > FileBytes)
            fail("invalid inline length", i);
        if (n >= NameUnits * 2 || length > volume_capacity || n + length + extra > used - pos ||
            ((flags & StoredDirectory) && (length || !extra)))
            fail("invalid state record length", i);
        MemoryFile *f = &files[i];
        if (!disk_name(&f->name, p + pos, n, 0))
            fail("invalid state name", i);
        for (unsigned j = 0; j < i; j++)
            if (same_disk_name(&files[j].name, &f->name))
                fail("duplicate state name", i);
        pos += n;
        f->directory = !!(flags & StoredDirectory);
        if (extra) {
            f->created = decode(p + pos, 8);
            f->accessed = decode(p + pos + 8, 8);
            f->written = decode(p + pos + 16, 8);
            if ((f->created | f->accessed | f->written) >> 63)
                fail("invalid state file time", i);
            pos += extra;
        }
        if (archived) {
            f->archive = archived;
            f->length = span;
            f->nonresident = 1;
            continue;
        }
        if (state_storage) {
            // The verified payload starts after the prefix and all
            // preceding data. Compact it towards lower addresses only.
            if (length > volume_capacity - volume_used || state_prefix() + volume_used > pos)
                fail("state volume quota", i);
            if (length) {
                f->bytes = volume + volume_used;
                memmove(f->bytes, p + pos, length);
                f->length = length;
                f->nonresident = length > resident_limit(&f->name);
                volume_used += length;
            }
        } else {
            if (!resize_contents(f, length))
                fail("state volume quota", i);
            if (length)
                memcpy(f->bytes, p + pos, length);
        }
        pos += length;
    }
    for (unsigned i = 0; i < file_count; i++)
        if (!disk_parent_exists(&files[i].name))
            fail("missing state directory", i);
    pos = reg_load(p, pos, used);
    pos = load_service_record(p, pos, used);
    pos = load_product_record(p, pos, used);
    if (!saved_product.fields[ProductId].ch[0] && registry_key_at(registry->keys, machine_keys + 1, 1))
        fail("machine software without product", pos);
    if (machine_saved(&env_machine_root)) {
        unsigned key = machine_saved(&env_machine_key);
        Name folder = {0};
        if (!saved_product.fields[ProductId].ch[0] || !key ||
            !decode_machine_path(find_value(key, &env_path_name), &folder))
            fail("invalid product environment", pos);
        MemoryFile *target = find_disk(&folder);
        if (!target || !target->directory || target->pending)
            fail("missing product environment directory", pos);
        session_path_folder = folder;
    }
    load_identities(p, pos, used);
    if (saved_service.bound) {
        MemoryFile *service = find_disk(&saved_service.image);
        if (!service || service->directory || !service->archive)
            fail("invalid service volume image", 0);
    }
    for (unsigned i = 0; i < file_count; i++) {
        const MemoryFile *f = files + i;
        // Every nonempty extent is disjoint. Its end must lie within
        // their total length, so the union cannot contain a gap.
        if (f->archive && (f->archive - 1 + f->length > archive_used || f->attributes != 0x21))
            fail("invalid package allocation or attributes", i);
    }
}
