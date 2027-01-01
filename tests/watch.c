// Exercise the trusted end of change notifications without the worker's
// input checks. Both channels deliberately reuse handle and slot numbers.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            quit(__LINE__ % 255 + 1);                                                              \
        }                                                                                          \
    } while (0)
static Message run(unsigned who, Message m) {
    object_request(who, &m);
    return m;
}
static void put(Message *m, const u16 *path) {
    while (*path) {
        encode(m->data + m->n, 2, *path++);
        m->n += 2;
    }
}
static Message path(unsigned who, unsigned op, const u16 *file) {
    Message m = {.op = op};
    if (op == OpenDisk) {
        m.a = 1;
        m.b = 7;
        m.c = 3 | OverlappedOpen | AcceptDirectory;
    }
    put(&m, file);
    return run(who, m);
}
static u32 rename_path(const u16 *old, const u16 *next) {
    Message m = {.op = MoveDisk};
    put(&m, old);
    m.a = m.n;
    put(&m, next);
    return run(1, m).error;
}
static void close_number(unsigned owner, u32 handle) {
    CHECK(run(owner, (Message){.op = CloseObject, .value = handle}).value);
}
static void add(const u16 *file) {
    Message m = {.op = OpenDisk, .a = 3, .b = 7, .c = 1};
    put(&m, file);
    m = run(1, m);
    CHECK(!m.error && m.value != ~0ul);
    close_number(1, m.value);
    advance_requests();
}
static Message request(u32 dir, u32 flags, u32 n) {
    return (Message){.op = QueueDirectory, .a = 15, .c = flags << WatchShift, .value = dir, .n = n};
}
static Message collect(unsigned who) {
    return run(who, (Message){.op = CollectRequest, .a = 15});
}
static void check_one(unsigned who, u32 code, const u16 *text) {
    Message m = collect(who);
    CHECK(m.value && !m.b && !m.c && m.n == m.a && m.n >= 12);
    CHECK(!decode(m.data, 4) && decode(m.data + 4, 4) == code);
    unsigned n = 0;
    for (; text[n]; n++)
        CHECK(decode(m.data + 12 + 2 * n, 2) == text[n]);
    CHECK(decode(m.data + 8, 4) == 2 * n && m.n == 12 + 2 * n);
    CHECK(collect(who).error == 87);
}
static void test_channel(void) {
    CHECK(path(1, CreateFolder, u"first").value);
    CHECK(path(1, CreateFolder, u"appx").value);
    CHECK(path(1, CreateFolder, u"app").value);
    u32 a = path(0, OpenDisk, u"app").value;
    u32 b = path(1, OpenDisk, u"appx").value;
    CHECK(a == b && a == FirstFile);
    Message r = request(a, WatchFile, 128);
    CHECK(run(0, request(a, 0, 10)).error == 87);
    CHECK(run(0, request(a, WatchFile, FileBytes + 1)).error == 87);
    CHECK(run(0, request(a, 512, 12)).error == 50);
    r.completion_event = a;
    CHECK(run(0, r).error == 6 && !watched);
    r.completion_event = 0;
    CHECK(run(0, r).error == 997 && run(0, r).error == 87);
    CHECK(run(1, r).error == 997);
    CHECK(path(1, RemoveFolder, u"first").value);
    CHECK(lookup(0, a)->file == files);
    CHECK(path(1, CreateFolder, u"app\\inside").value);
    add(u"app\\inside\\a");
    CHECK(!pipe_notice(0) && !pipe_notice(1));
    add(u"appx\\春");
    CHECK(!pipe_notice(0) && pipe_notice(1) == (1u << 15));
    CHECK(collect(0).error == 87);
    check_one(1, ActionAdded, u"春");
    CHECK(!lookup(0, a)->cursor->completed);
    CHECK(run(1, (Message){.op = CancelRequests, .value = b, .a = 1u << 15, .c = 1}).error == 1168);
    CHECK(rename_path(u"app", u"app\\inside\\bad") == 5);
    CHECK(!rename_path(u"app", u"new"));
    CHECK(!find_disk(&(Name){u"app\\inside\\a"}) && find_disk(&(Name){u"new\\inside\\a"}));
    add(u"new\\秋");
    check_one(0, ActionAdded, u"秋");
    CHECK(lookup(0, a)->cursor->completed);
    CHECK(path(1, CreateFolder, u"app").value);
    add(u"app\\other");
    CHECK(run(0, r).error == 997);
    advance_requests();
    CHECK(!pipe_notice(0) && !pipe_notice(1));
    close_number(0, a);
    Message m = collect(0);
    CHECK(m.value && m.b == 0x10b && !m.n);
    close_number(1, b);
    CHECK(!watched && !pipe_notice(0) && !pipe_notice(1));
}
static void test_security(void) {
    u32 dir = path(0, OpenDisk, u"new").value;
    CHECK(run(0, request(dir, WatchSecurity, 128)).error == 997);
    Message req = {.op = FileProtection, .a = 4, .c = 1};
    put(&req, u"new\\秋");
    req.b = req.n;
    req.n += 8;
    encode(req.data + req.b, 8, 0x80002);
    MemoryFile *file = find_disk(&(Name){u"new\\秋"});
    CHECK(file && !file->acl.control);
    Message m = req;
    m.n = FileBytes + 1;
    CHECK(file_security_request(1, &m) == 87 && !m.n);
    m = req;
    m.b = m.n + 2;
    CHECK(file_security_request(1, &m) == 87 && !m.n);
    m = req;
    m.value = dir;
    CHECK(file_security_request(1, &m) == 87);
    m = req;
    m.a = 8;
    CHECK(file_security_request(1, &m) == 50);
    m = req;
    m.data[m.b + 4] = 1;
    CHECK(file_security_request(1, &m) == 1336);
    m = req;
    m.n += 16;
    encode(m.data + m.b, 8, 0x100180002ul);
    encode(m.data + m.b + 8, 4, 0x100000);
    m.data[m.b + 16] = 1;
    m.data[m.b + 17] = 15; // SID exceeds the ACE, despite a plausible outer size.
    CHECK(file_security_request(1, &m) == 1336);
    m = req;
    m.n += 16;
    encode(m.data + m.b, 8, 0x100180002ul);
    encode(m.data + m.b + 8, 4, 0x100002);
    m.data[m.b + 16] = 1;
    CHECK(file_security_request(1, &m) == 50);
    CHECK(!file->acl.control && !pipe_notice(0));
    m = req;
    CHECK(!file_security_request(1, &m) && !m.n && file->acl.size == 8);
    advance_requests();
    check_one(0, ActionModified, u"秋");
    CHECK(path(0, OpenDisk, u"new\\秋").error == 5);
    CHECK(path(1, UnlinkDisk, u"new\\秋").error == 5);
    CHECK(path(0, DeleteDisk, u"new\\秋").error == 5);
    CHECK(path(0, ReadAttributes, u"new\\秋").error == 5);
    CHECK(path(0, PathDetails, u"new\\秋").error == 5);
    m = req;
    m.n = m.b;
    CHECK(!file_security_request(1, &m) && file->acl.control == 4 && !file->acl.size);
    close_number(0, dir);
    CHECK(!watched);
}
static void test_overflow(void) {
    u32 h = path(0, OpenDisk, u"new").value;
    Message r = request(h, WatchFile | WatchSubtree, 24);
    CHECK(run(0, r).error == 997);
    CHECK(!rename_path(u"new\\秋", u"new\\空"));
    advance_requests();
    Message m = collect(0);
    CHECK(m.value && m.b == 0x10c && !m.n && !m.a);
    CHECK(path(1, DeleteDisk, u"new\\空").value);
    CHECK(run(0, r).error == 997);
    advance_requests();
    check_one(0, ActionRemoved, u"空");
    add(u"new\\inside\\冬");
    r.n = 128;
    CHECK(run(0, r).error == 997);
    advance_requests();
    m = collect(0);
    CHECK(m.value && m.b == 0x10c && !m.n);
    // Last close releases the original capacity, including buffered data.
    close_number(0, h);
    r.value = path(0, OpenDisk, u"new").value;
    CHECK(run(0, r).error == 997);
    CHECK(path(1, DeleteDisk, u"new\\inside\\冬").value);
    advance_requests();
    check_one(0, ActionRemoved, u"inside\\冬");
    close_number(0, r.value);
}
static void test_signal(void) {
    u32 a = path(0, OpenDisk, u"new").value;
    u32 b = path(1, OpenDisk, u"app").value;
    Message arm = {.op = ArmChange, .value = a, .a = WatchFile};
    Message next = {.op = RepeatChange, .value = a};
    CHECK(run(0, next).error == 6);
    Handle *h = lookup(0, a);
    u32 rights = h->granted;
    h->granted &= ~1u;
    CHECK(run(0, arm).error == 5 && !watched);
    h->granted = rights;
    arm.n = 1;
    CHECK(run(0, arm).error == 87 && !watched);
    arm.n = 0;
    Message peer = {.op = RepeatChange, .value = b};
    CHECK(run(0, arm).value);
    CHECK(run(1, (Message){.op = ArmChange, .value = b, .a = WatchFile}).value);
    CHECK(run(0, arm).error == 50);
    CHECK(run(0, request(a, WatchFile, 16)).error == 50);
    CHECK(!h->cursor->completed && !lookup(1, b)->cursor->completed);
    CHECK(run(0, next).error == 87);
    add(u"new\\通知");
    CHECK(h->cursor->completed && !lookup(1, b)->cursor->completed);
    CHECK(run(1, peer).error == 87 && h->cursor->completed);
    add(u"new\\次");
    add(u"new\\さらに");
    next.b = 1;
    CHECK(run(0, next).error == 87 && h->cursor->completed);
    next.b = 0;
    CHECK(run(0, next).value && h->cursor->completed);
    CHECK(run(0, next).value && !h->cursor->completed);
    close_number(0, a);
    CHECK(run(0, next).error == 6);
    add(u"app\\後");
    CHECK(lookup(1, b)->cursor->completed);
    close_number(1, b);
    CHECK(!watched);
    CHECK(path(0, CreateFolder, u"empty").value);
    a = path(0, OpenDisk, u"empty").value;
    CHECK(run(0, (Message){.op = ArmChange, .value = a, .a = WatchFile}).value);
    CHECK(!lookup(0, a)->cursor->completed);
    CHECK(path(1, RemoveFolder, u"empty").value);
    CHECK(lookup(0, a)->cursor->completed && lookup(0, a)->file->pending);
    close_number(0, a);
    CHECK(!watched && !find_disk(&(Name){u"empty"}));
}
// Caller 1 requests the move while caller 0 is listening and has a reader.
// A failed operation must leave both names and the notification queue intact.
static void test_move_readers(void) {
    Name a = {u"app\\南"}, b = {u"app\\北"};
    add(a.ch);
    add(b.ch);
    u64 first = find_disk(&a)->identity, second = find_disk(&b)->identity;
    u32 dir = path(0, OpenDisk, u"app").value;
    Message r = request(dir, WatchFile, 128);
    CHECK(run(0, r).error == 997);
    Message move = {.op = MoveDisk, .b = 1};
    put(&move, a.ch);
    move.a = move.n;
    put(&move, b.ch);
    for (unsigned i = 0; i < 3; ++i) {
        Message reader = {.op = OpenDisk, .a = 1, .b = i == 2 ? 7 : 3, .c = 3};
        put(&reader, i ? b.ch : a.ch);
        Message h = run(0, reader);
        CHECK(h.value != ~0ul && !h.error);
        CHECK(run(1, move).error == (i ? 5 : 32));
        Message copy = move;
        copy.op = CopyDisk;
        copy.b = 0;
        if (i)
            CHECK(run(1, copy).error == 32);
        advance_requests();
        CHECK(!pipe_notice(0) && !pipe_notice(1));
        CHECK(find_disk(&a)->identity == first && find_disk(&b)->identity == second);
        CHECK(lookup(0, h.value)->file == (i ? find_disk(&b) : find_disk(&a)));
        close_number(0, h.value);
    }
    CHECK(run(1, move).value);
    advance_requests();
    check_one(0, ActionRemoved, u"北");
    CHECK(!find_disk(&a) && find_disk(&b)->identity == first);
    CHECK(run(0, r).error == 997);
    advance_requests();
    Message pair = collect(0);
    CHECK(pair.value && !pair.b && pair.n == 30 && decode(pair.data, 4) == 16);
    CHECK(decode(pair.data + 4, 4) == ActionBefore && decode(pair.data + 12, 2) == u'南');
    CHECK(decode(pair.data + 20, 4) == ActionAfter && decode(pair.data + 28, 2) == u'北');
    close_number(0, dir);
    CHECK(path(1, DeleteDisk, b.ch).value);
}
// A relative path with the same spelling refers to the same stream.
// A spelling-only change reports removal, then both names in a second completion.
static void test_move_spelling(void) {
    Name lower = {u"app\\a"}, upper = {u"app\\A"};
    add(lower.ch);
    MemoryFile *source = find_disk(&lower);
    u64 id = source->identity;
    u32 dir = path(0, OpenDisk, u"app").value;
    Message r = request(dir, WatchFile, 128);
    CHECK(run(0, r).error == 997);
    Message move = {.op = MoveDisk};
    put(&move, lower.ch);
    move.a = move.n;
    put(&move, lower.ch);
    source->changed = 83;
    state_dirty = 0;
    CHECK(run(1, move).value);
    move.b = 1;
    CHECK(run(1, move).value);
    advance_requests();
    CHECK(!pipe_notice(0) && !pipe_notice(1) && !state_dirty);
    CHECK(find_disk(&lower) == source && source->identity == id && source->changed == 83);
    Message copy = move;
    copy.op = CopyDisk;
    copy.b = 0;
    CHECK(run(1, copy).error == 32);
    Message reader = {.op = OpenDisk, .a = 1, .b = 3, .c = 3};
    put(&reader, lower.ch);
    Message h = run(0, reader);
    CHECK(h.value != ~0ul && !h.error);
    CHECK(run(1, move).error == 32);
    move.n = move.a;
    put(&move, upper.ch);
    CHECK(run(1, move).error == 32);
    advance_requests();
    CHECK(!pipe_notice(0) && !pipe_notice(1) && same_name(&source->name, &lower));
    close_number(0, h.value);
    CHECK(run(1, move).value);
    advance_requests();
    check_one(0, ActionRemoved, u"a");
    CHECK(run(0, r).error == 997);
    advance_requests();
    Message pair = collect(0);
    CHECK(pair.value && !pair.b && pair.n == 30 && decode(pair.data, 4) == 16);
    CHECK(decode(pair.data + 4, 4) == ActionBefore && decode(pair.data + 12, 2) == u'a');
    CHECK(decode(pair.data + 20, 4) == ActionAfter && decode(pair.data + 28, 2) == u'A');
    CHECK(state_dirty && source->identity == id && same_name(&source->name, &upper));
    close_number(0, dir);
    CHECK(path(1, DeleteDisk, upper.ch).value);
}
static void test_replace(void) {
    add(u"app\\甲");
    add(u"app\\乙");
    MemoryFile *old = find_disk(&(Name){u"app\\甲"});
    MemoryFile *next = find_disk(&(Name){u"app\\乙"});
    u64 ids[] = {old->identity, next->identity};
    CHECK(ids[0] && ids[1] && ids[0] != ids[1]);
    old->created = 71;
    next->created = 83;
    old->acl.control = FileDaclPresent | FileDaclProtected;
    u32 dir = path(0, OpenDisk, u"app").value;
    Message r = request(dir, WatchFile | WatchExtended, 512);
    CHECK(run(0, r).error == 997);
    Message replace = {.op = ReplaceDisk};
    put(&replace, u"app\\甲");
    replace.a = replace.n;
    put(&replace, u"app\\乙");
    replace.b = replace.n - replace.a;
    put(&replace, u"app\\丙");
    Message bad = replace;
    bad.a = ~0u;
    CHECK(run(1, bad).error == 123);
    bad = replace;
    bad.b = ~0u;
    CHECK(run(1, bad).error == 123);
    bad = replace;
    --bad.n;
    CHECK(run(1, bad).error == 123);
    bad = replace;
    bad.n = sizeof bad.data + 1;
    CHECK(run(1, bad).error == 123);
    bad = replace;
    bad.c = 1;
    CHECK(run(1, bad).error == 50);
    bad = replace;
    encode(bad.data + bad.n - 2, 2, u'甲');
    CHECK(run(1, bad).error == 87);
    old->image_owners = 1;
    CHECK(run(1, replace).error == 32);
    old->image_owners = 0;
    next->archive = 1;
    CHECK(run(1, replace).error == 5);
    next->archive = 0;
    next->acl.control = FileSystemOwner;
    CHECK(run(1, replace).error == 5);
    next->acl.control = 0;
    old->acl.size = 8;
    encode(old->acl.data, 8, 0x80002); // Empty DACL.
    CHECK(run(1, replace).error == 5);
    old->acl.size = 0;
    CHECK(!next->acl.control && next->created == 83 && old->created == 71);
    CHECK(!find_disk(&(Name){u"app\\丙"}));
    CHECK(run(1, replace).value);
    advance_requests();
    Message first = collect(0);
    CHECK(first.value && !first.b && first.n == 174);
    CHECK(run(0, r).error == 997);
    advance_requests();
    Message second = collect(0);
    CHECK(second.value && !second.b && second.n == 174);
    const u16 names[] = {u'甲', u'丙', u'乙', u'甲'};
    for (unsigned i = 0; i < 4; i++) {
        const u8 *p = (i < 2 ? first.data : second.data) + 88 * (i & 1);
        CHECK(decode(p + 4, 4) == ActionBefore + (i & 1));
        CHECK(decode(p + 64, 8) == ids[i / 2] && decode(p + 84, 2) == names[i]);
    }
    CHECK(find_disk(&(Name){u"app\\甲"}) == next && find_disk(&(Name){u"app\\丙"}) == old);
    CHECK(!find_disk(&(Name){u"app\\乙"}) && old->acl.control == next->acl.control &&
          next->created == 71);
    close_number(0, dir);
    CHECK(path(1, DeleteDisk, u"app\\甲").value && path(1, DeleteDisk, u"app\\丙").value);
}
static void test_detached(void) {
    u32 before = file_count, bytes = volume_used;
    add(u"app\\旧");
    add(u"app\\新");
    Message open = {.op = OpenDisk, .a = 0x10003, .b = 7, .c = 3};
    put(&open, u"app\\旧");
    u32 writer = run(0, open).value, reader = run(1, open).value;
    MemoryFile *old = lookup(0, writer)->file;
    CHECK(old && lookup(1, reader)->file == old);
    u64 replacement = find_disk(&(Name){u"app\\新"})->identity;
    Message swap = {.op = ReplaceDisk};
    put(&swap, u"app\\旧");
    swap.a = swap.n;
    put(&swap, u"app\\新");
    swap.b = swap.n - swap.a;
    CHECK(run(1, swap).value);
    CHECK(old->pending == DetachedStream && lookup(1, reader)->file == old);
    CHECK(run(1, (Message){.op = MarkDeletion, .value = reader}).error == 5);
    CHECK(old->pending == DetachedStream);
    // Only the current stream can notify a parent or be opened by name.
    u32 dir = path(0, OpenDisk, u"app").value;
    CHECK(run(0, (Message){.op = ArmChange, .a = WatchFile | WatchSize | WatchWrite, .value = dir})
              .value);
    CHECK(run(0, (Message){.op = WriteDisk, .value = writer, .n = 3, .data = {6, 4, 2}}).value);
    CHECK(volume_used == bytes + 3);
    close_number(0, writer);
    CHECK(file_count == before + 2 && lookup(1, reader)->file == old);
    Message m = run(1, (Message){.op = ReadDisk, .value = reader, .n = 5});
    CHECK(m.value && m.n == 3 && decode(m.data, 3) == 0x020406);
    u32 current = run(0, open).value;
    CHECK(lookup(0, current)->file->identity == replacement && !lookup(0, current)->file->length);
    close_number(1, reader);
    CHECK(!lookup(0, dir)->cursor->completed && file_count == before + 1 && volume_used == bytes);
    CHECK(lookup(0, current)->file == find_disk(&(Name){u"app\\旧"}));
    CHECK(lookup(0, current)->file->identity == replacement);
    close_number(0, current);
    CHECK(path(1, DeleteDisk, u"app\\旧").value && lookup(0, dir)->cursor->completed);
    close_number(0, dir);
    CHECK(file_count == before && !watched);
}
static void test_extended(void) {
    u32 dir = path(0, OpenDisk, u"app").value;
    CHECK(run(0, request(dir, WatchFile | WatchFormat, 256)).error == 87);
    CHECK(run(0, request(dir, WatchExtended, 256)).error == 87 && !watched);
    Message r = request(dir, WatchFile | WatchExtended, 512);
    CHECK(run(0, r).error == 997);
    u64 root = lookup(0, dir)->file->identity;
    add(u"app\\春");
    u64 id = find_disk(&(Name){u"app\\春"})->identity;
    CHECK(id && root && id != root);
    Message m = collect(0);
    CHECK(m.n == 86 && !m.b && decode(m.data + 4, 4) == ActionAdded);
    CHECK(decode(m.data + 64, 8) == id && decode(m.data + 72, 8) == root);
    CHECK(decode(m.data + 80, 4) == 2 && decode(m.data + 84, 2) == u'春');
    // Keep the rename in the queue through deletion and replacement. The
    // records still describe the first file and have zeroed DWORD padding.
    CHECK(!rename_path(u"app\\春", u"app\\夏"));
    CHECK(path(1, DeleteDisk, u"app\\夏").value);
    add(u"app\\夏");
    CHECK(find_disk(&(Name){u"app\\夏"})->identity != id);
    CHECK(run(0, r).error == 997);
    advance_requests();
    m = collect(0);
    CHECK(!m.b && m.n == 350);
    u64 next = find_disk(&(Name){u"app\\夏"})->identity;
    const u32 actions[] = {ActionBefore, ActionAfter, ActionRemoved, ActionAdded};
    for (unsigned i = 0; i < 4; i++) {
        const u8 *p = m.data + 88 * i;
        CHECK(decode(p, 4) == (i == 3 ? 0 : 88) && decode(p + 4, 4) == actions[i]);
        CHECK(decode(p + 64, 8) == (i == 3 ? next : id) && decode(p + 72, 8) == root);
        CHECK(decode(p + 80, 4) == 2 && decode(p + 84, 2) == (i ? u'夏' : u'春'));
        CHECK(i == 3 || !decode(p + 86, 2));
    }
    r.n = 174;
    CHECK(run(0, r).error == 997);
    CHECK(!rename_path(u"app\\夏", u"app\\秋"));
    advance_requests();
    m = collect(0);
    CHECK(find_disk(&(Name){u"app\\秋"})->identity == next);
    CHECK(m.n == 174 && !m.b && decode(m.data, 4) == 88 && !decode(m.data + 86, 2));
    for (unsigned i = 0; i < 2; i++) {
        const u8 *p = m.data + 88 * i;
        CHECK(decode(p + 4, 4) == ActionBefore + i);
        CHECK(!decode(p + 40, 8) && !decode(p + 48, 8) && !decode(p + 60, 4));
        CHECK(decode(p + 64, 8) == next && decode(p + 72, 8) == root);
        CHECK(decode(p + 80, 4) == 2 && decode(p + 84, 2) == (i ? u'秋' : u'夏'));
    }
    close_number(0, dir);
    CHECK(path(1, DeleteDisk, u"app\\秋").value && !watched);
    CHECK(path(0, CreateFolder, u"short").value);
    r.value = path(0, OpenDisk, u"short").value;
    CHECK(run(0, r).error == 997 && path(1, RemoveFolder, u"short").value);
    advance_requests();
    m = collect(0);
    CHECK(m.value && m.b == 0xc0000056u && !m.n);
    CHECK(run(0, r).error == 5);
    close_number(0, r.value);
    CHECK(!watched);
}
static void test_capacity(void) {
    u32 handles[WatchSlots + 1];
    for (unsigned i = 0; i <= WatchSlots; i++) {
        handles[i] = path(0, OpenDisk, u"new").value;
        Message r = request(handles[i], WatchFile, 128);
        Message m = run(0, r);
        if (i == WatchSlots) {
            CHECK(!m.value && m.error == 8);
            break;
        }
        CHECK(m.error == 997);
        CHECK(run(0, (Message){.op = CancelRequests, .value = handles[i], .a = 1u << 15, .c = 1})
                  .value);
        CHECK(collect(0).b == 0xc0000120u);
    }
    close_number(0, handles[0]);
    CHECK(run(0, request(handles[WatchSlots], WatchFile, 128)).error == 997);
    release_all(0);
    CHECK(!watched && !pipe_notice(0) && !pipe_store->active[0]);
}
static void test_name_storage(void) {
    const Name short_name = {.ch = {'a', '.', 't', 'x', 't'}};
    const Name long_name = {
        .ch = {'D', 'i', 'r', '\\', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i'}};
    CHECK(notify_name_flags(&short_name, 0) == 3 && notify_name_flags(&long_name, 0) == 1);
    unsigned with_alias = resident_limit(&long_name);
    unsigned short_limit = resident_limit(&short_name);
    long_names_only = 1;
    CHECK(resident_limit(&short_name) == short_limit);
    CHECK(resident_limit(&long_name) == 728 && with_alias < 728);
    CHECK(notify_name_flags(&short_name, 0) == 0 && notify_name_flags(&long_name, 0) == 0);
    CHECK(notify_name_flags(&long_name, 1) == 0x80);
    CHECK(rounded_stream(&long_name, 727, 0) == 728);
    CHECK(rounded_stream(&long_name, 729, 0) == ClusterBytes);
    CHECK(rounded_stream(&long_name, 1, 1) == ClusterBytes);
    long_names_only = 0;
    CHECK(resident_limit(&long_name) == with_alias);
}
static void test_waitable(void) {
    CHECK(!armed_timers);
    Message request = {.op = OpenTimer, .a = 2};
    put(&request, u"deadline");
    Message created = run(0, request);
    CHECK(created.value && !created.error);
    u64 h = created.value;
    SyncObject *timer = lookup(0, h)->sync;
    CHECK(timer && timer->kind == OpenTimer && !timer->manual && !timer->signaled);
    request.op = FindTimer;
    request.a = CanWait;
    Message reader = run(1, request);
    CHECK(reader.value && !reader.error && lookup(1, reader.value)->sync == timer);
    Message set = {.op = ArmTimer, .value = h, .a = 3, .b = 0xfffffff6u, .c = ~0u};
    Message m = set;
    m.value = reader.value;
    CHECK(change_waitable(1, &m, 100, 0) == 5 && !armed_timers);
    m = set;
    m.n = 1;
    CHECK(change_waitable(0, &m, 100, 0) == 87 && !armed_timers);
    m = set;
    CHECK(!change_waitable(0, &m, 100, 0) && m.value && timer->due == 1100);
    m = set;
    m.a = 0x80000000u;
    CHECK(change_waitable(0, &m, 105, 0) == 87 && timer->due == 1100);
    m = set;
    CHECK(change_waitable(0, &m, ~0ul - 10, 0) == 87 && timer->due == 1100);
    WaitSet *w = &wait_sets[1][0];
    *w = (WaitSet){.n = 1, .handles = {reader.value}};
    u64 limit = ~0ul;
    timer_wait_limit(1, 0, &limit);
    CHECK(limit == 1100);
    expire_timers(1099);
    CHECK(!timer->signaled);
    expire_timers(1100);
    CHECK(timer->signaled && timer->due == 3001100);
    expire_timers(9001245);
    CHECK(timer->signaled && timer->due == 12001100);
    u32 status = 0;
    CHECK(!try_set(1, 0, &status) && !status && !timer->signaled);
    CHECK(try_set(1, 0, &status) == WaitTimedOut);
    m = (Message){.op = StopTimer, .value = h};
    CHECK(!change_waitable(0, &m, 12001101, 0) && timer->signaled && !armed_timers);
    m = (Message){.op = ArmTimer, .value = h, .b = 3333};
    CHECK(!change_waitable(0, &m, 13000000, 3332) && !timer->signaled && timer->due == 13000100);
    *w = (WaitSet){0};
    close_number(0, h);
    CHECK(armed_timers && timer->refs == 1);
    close_number(1, reader.value);
    CHECK(!armed_timers && !timer->refs);
    m = set;
    CHECK(change_waitable(0, &m, 13000000, 0) == 6);
}
static void test_timer_notices(void) {
    Message request = {.op = OpenTimer};
    put(&request, u"apc-clock");
    u64 h = run(0, request).value;
    request.op = FindTimer;
    request.a = CanChange;
    u64 peer = run(1, request).value;
    u64 second = run(0, (Message){.op = OpenTimer}).value;
    CHECK(h && peer && second && !armed_timers && !timer_pending);
    SyncObject *o = lookup(0, h)->sync;
    unsigned slot = o - objects;
    u32 bit = 1u << slot;
    Message periodic = {.op = ArmTimer, .value = h, .inherit = 4, .a = 5, .b = 102};
    Message m = periodic;
    CHECK(!change_waitable(0, &m, 2000, 100) && m.a == slot + 1 && timer_bound[0] == bit);
    m = periodic;
    m.inherit = TimerReplaceOnly | 2;
    CHECK(change_waitable(0, &m, 2010, 100) == 8 && o->due == 2200);
    m = periodic;
    m.value = peer;
    m.inherit |= TimerReplaceOnly;
    CHECK(change_waitable(1, &m, 2010, 100) == 8 && o->due == 2200);
    m = periodic;
    m.inherit = TimerReplaceOnly;
    CHECK(change_waitable(0, &m, 2010, 100) == 87 && o->due == 2200);
    m = periodic;
    m.inherit = 2 * (ThreadLimit + 1);
    CHECK(change_waitable(0, &m, 2010, 100) == 87 && timer_bound[0] == bit);
    m = (Message){.op = ArmTimer, .value = second, .inherit = 2, .b = 101};
    CHECK(!change_waitable(0, &m, 2000, 100) && m.a != slot + 1);
    unsigned one = m.a;
    u64 limit = ~0ul;
    CHECK(!timer_notice_wait(1, &limit) && limit == ~0ul);
    CHECK(!timer_notice_wait(0, &limit) && limit == 2100);
    expire_timers(16002000);
    CHECK(timer_notice_wait(0, &limit) && !timer_notice_wait(1, &limit));
    m = (Message){.op = TimerReceive, .c = 1};
    receive_timer_notice(0, &m);
    CHECK(m.error == 87 && !timer_reported);
    m = (Message){.op = TimerReceive};
    receive_timer_notice(0, &m);
    CHECK(m.value == 101 && m.b == one && m.c && m.a == timer_bound[0]);
    m = (Message){.op = TimerReceive, .a = one};
    receive_timer_notice(1, &m);
    CHECK(!m.value && !m.a);
    m = (Message){.op = TimerReceive, .a = one};
    receive_timer_notice(0, &m);
    CHECK(m.value == 1 && m.a == bit);
    m = (Message){.op = TimerReceive};
    receive_timer_notice(0, &m);
    CHECK(m.value == 102 && m.b == slot + 1 && !m.c && timer_reported == bit);
    limit = ~0ul;
    CHECK(!timer_notice_wait(0, &limit) && limit == ~0ul);
    // A peer can cancel through a different handle before dispatch.
    m = (Message){.op = StopTimer, .value = peer};
    CHECK(!change_waitable(1, &m, 16003000, 0) && o->signaled && !m.a);
    m = (Message){.op = TimerReceive, .a = slot + 1};
    receive_timer_notice(0, &m);
    CHECK(!m.value && !m.a && !timer_reported && !timer_pending);
    m = periodic;
    CHECK(!change_waitable(0, &m, 2000, 100));
    expire_timers(2200);
    m = (Message){.op = TimerReceive};
    receive_timer_notice(0, &m);
    CHECK(m.value == 102);
    m = (Message){.op = TimerReceive, .a = slot + 1};
    receive_timer_notice(0, &m);
    CHECK(m.value && m.a == bit && !timer_pending);
    CHECK(!timer_notice_wait(0, &limit) && limit == 5002200);
    retire_timer_notices(0, 0);
    CHECK(armed_timers == bit);
    retire_timer_notices(0, 1);
    CHECK(!armed_timers && !timer_bound[0] && o->signaled);
    m = periodic;
    CHECK(!change_waitable(0, &m, 2000, 100));
    close_number(0, h);
    CHECK(armed_timers == bit && timer_bound[0] == bit);
    close_number(1, peer);
    CHECK(!armed_timers && !timer_bound[0]);
    close_number(0, second);
}
static u64 mock_watch_now;
static u64 watch_now(void) {
    return mock_watch_now;
}
static Message registration(unsigned owner, unsigned op, u32 slot, u64 h, u64 until,
                            unsigned error) {
    Message q = {.op = op, .a = slot, .b = (u32)until, .c = until >> 32, .value = h};
    CHECK(pool_watch_request(owner, &q, watch_now) == error);
    CHECK(q.value == !error);
    return q;
}
static void test_pool_watch(void) {
    mock_watch_now = 100;
    for (unsigned manual = 0; manual < 2; manual++) {
        Message req = {.op = OpenEvent, .a = manual};
        put(&req, u"scope");
        u64 first = run(0, req).value;
        req.op = FindEvent;
        req.a = CanWait;
        u64 other = run(1, req).value;
        req.a = CanChange;
        u64 restricted = run(1, req).value;
        CHECK(first && other && restricted);
        SyncObject *o = lookup(0, first)->sync;
        CHECK(o == lookup(1, other)->sync && o->refs == 3);
        registration(0, PoolWatchBind, 2, first, ~0ul, 0);
        registration(1, PoolWatchBind, 2, other, ~0ul, 0);
        registration(1, PoolWatchBind, 2, restricted, ~0ul, 5);
        registration(0, PoolWatchBind, PoolWaitSlots, first, 0, 87);
        registration(0, PoolWatchBind, 2, 0, 1, 87);
        registration(1, PoolCheckEvent, 0, restricted, 0, 0);
        registration(1, PoolCheckEvent, 0, other, 0, 5);
        registration(1, PoolCheckEvent, 1, restricted, 0, 87);
        registration(1, PoolCheckEvent, 0, restricted, 1, 87);
        registration(0, PoolCheckEvent, 0, 0, 0, 87);
        CHECK(!o->signaled && o->refs == 5);
        registration(1, PoolWatchDrop, 2, other, 0, 5);
        registration(0, PoolWatchDrop, 2, first, 1, 87);
        registration(1, PoolWatchTake, 0, other, 0, 87);
        Message malformed = {.op = PoolWatchBind, .a = 2, .n = 1};
        CHECK(pool_watch_request(1, &malformed, watch_now) == 87 && !malformed.n);
        CHECK(o->refs == 5 && !run(0, (Message){.op = Pulse, .value = first}).error);
        CHECK(!o->signaled && o->refs == 4 - manual);
        Message q = registration(1, PoolWatchTake, 0, 0, 0, 0);
        CHECK(q.a == (manual ? 3 : 0) && !q.b && !q.c);
        q = registration(1, PoolWatchDrop, 2, restricted, 0, 0);
        CHECK(q.a == !manual && !q.b && !q.c);
        q = registration(0, PoolWatchBind, 2, 0, 0, 0);
        CHECK(!q.a && q.b == 1 && !q.c && o->refs == 3);
        mock_watch_now = 100;
        registration(0, PoolWatchBind, 4, first, 125, 0);
        u64 limit = ~0ul;
        CHECK(!pool_deadlines(0, 120, &limit) && limit == 125);
        mock_watch_now = 130;
        CHECK(!run(0, (Message){.op = Signal, .value = first}).error);
        CHECK(o->signaled && !o->watches);
        q = registration(0, PoolWatchBind, 4, first, ~0ul, 0);
        CHECK(!q.a && q.b == WaitTimedOut + 1 && q.c && o->signaled == manual);
        q = registration(0, PoolWatchTake, 0, 0, 0, 0);
        CHECK(q.a == 5 && !q.b && !q.c);
        CHECK(!run(0, (Message){.op = Reset, .value = first}).error);
        registration(0, PoolWatchBind, 3, first, ~0ul, 0);
        registration(1, PoolWatchBind, 3, other, ~0ul, 0);
        close_number(1, restricted);
        close_number(1, other);
        close_number(0, first);
        CHECK(o->refs == 2);
        clear_pool_watches(0);
        CHECK(o->refs == 1 && o->watches && o->watches->owner == 1);
        clear_pool_watches(1);
        CHECK(!o->refs && !o->watches);
    }
    u64 mutex = run(0, (Message){.op = OpenMutex}).value;
    CHECK(mutex);
    registration(0, PoolWatchBind, 0, mutex, 0, 50);
    registration(0, PoolCheckEvent, 0, mutex, 0, 6);
    registration(0, PoolWatchDrop, 0, mutex, 0, 6);
    close_number(0, mutex);
    registration(0, PoolWatchBind, 0, mutex, 0, 6);
}
void boot(void) {
    test_name_storage();
    static PipeStore store;
    pipe_store = &store;
    test_channel();
    test_security();
    test_overflow();
    test_signal();
    test_move_readers();
    test_move_spelling();
    test_replace();
    test_detached();
    test_extended();
    test_capacity();
    test_waitable();
    test_timer_notices();
    test_pool_watch();
    quit(0);
}
