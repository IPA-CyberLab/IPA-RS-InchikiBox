#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/flags.h"
#include "../src/arm.h"
#include "../src/x64.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static u64 rpc(Message *m) {
    m->error = last_error;
    if (m->op == AcquireView) {
        CHECK(acquire_view(0, m, 1));
    } else if (m->op == FinishView) {
        CHECK(finish_view(0, m));
    } else
        object_request(0, m);
    last_error = m->error;
    return m->value;
}
#include "../src/nls.h"
#include "../src/sectionapi.h"
#include "../src/view.h"
static void one(u32 bits, unsigned n) {
    pc = exe.va;
    encode(exe.bytes, n, bits);
    executing = 1;
    if (arm)
        step_arm();
    else
        step_x64();
    executing = 0;
    if (transfer_view.slot)
        end_access();
    CHECK(!grant.owner && pc == exe.va + n);
}
static void file_views(void) {
    file_count = 2;
    files[0].name.ch[0] = 'p';
    files[1] = (MemoryFile){.name.ch = {'f'}};
    CHECK(resize_contents(files + 1, 2));
    encode(files[1].bytes, 2, 0x0d0c);
    Message open = {.op = OpenDisk, .n = 2, .data = {'f'}, .a = 3, .b = 7, .c = 3};
    object_request(0, &open);
    u64 handle = open.value;
    CHECK(lookup(0, handle));
    Message wrong = {.op = CreateSection, .value = handle, .a = 4, .b = 9};
    object_request(1, &wrong);
    CHECK(!wrong.value && wrong.error == 6 && files[1].length == 2);
    Message extend = {.op = CreateSection, .value = handle, .a = 2, .b = 9};
    object_request(0, &extend);
    CHECK(!extend.value && extend.error == 5 && files[1].length == 2);
    u64 s = section_api(ApiCreateFileMappingW, (u64[]){handle, 0, 4, 0, 12, 0});
    CHECK(s && files[1].length == 12 && !files[1].bytes[10]);
    u64 a = section_api(ApiMapViewOfFile, (u64[]){s, 2, 0, 0, 0});
    u64 t = section_api(ApiCreateFileMappingW, (u64[]){handle, 0, 4, 0, 0, 0});
    u64 b = section_api(ApiMapViewOfFile, (u64[]){t, 2, 0, 0, 0});
    CHECK(a && b && a != b);
    release(lookup(0, s));
    release(lookup(0, t));
    CHECK(mapped_file(&files[1], 1));
    Message end = {.op = EndDisk, .value = handle};
    object_request(0, &end);
    CHECK(!end.value && end.error == 1224);
    Message shrink = {.op = OpenDisk, .n = 2, .data = {'f'}, .a = 3, .b = 7, .c = 2};
    object_request(1, &shrink);
    CHECK(shrink.value == ~0ul && shrink.error == 1224);
    release(lookup(0, handle));
    approved[1].reference = files[1].bytes;
    approved[1].name = files[1].name;
    CHECK(pin_image(1) == 32);
    Message no_share = {.op = OpenDisk, .n = 2, .data = {'f'}, .a = 1, .b = 1, .c = 3};
    object_request(1, &no_share);
    CHECK(no_share.value == ~0ul && no_share.error == 32);
    Message del = {.op = DeleteDisk, .n = 2, .data = {'f'}};
    CHECK(disk_path_operation(&del) == 32);
    // Compaction must retarget every section, even with no open file handles.
    remove_disk(&files[0]);
    CHECK(file_count == 1 && mapped_file(files, 1) && !mapped_file(files + 1, 0));
    arm = 1;
    reg[8] = a;
    reg[10] = 999;
    one(0xc85ffd09, 4);
    CHECK(reg[9] == 0x0d0c && exclusive_bytes == 8);
    u8 v = 12;
    state_dirty = 0;
    copy_buffer(b, &v, 1, W);
    CHECK(state_dirty);
    one(0xc80bfd0a, 4); // equal bytes via another mapping still break the reservation
    CHECK(reg[11] == 1 && files[0].bytes[0] == 12);
    v = 99;
    copy_buffer(b + 11, &v, 1, W);
    CHECK(files[0].bytes[11] == 99);
    v = 0;
    copy_buffer(a + 11, &v, 1, R);
    CHECK(v == 99);
    CHECK(!section_api(ApiFlushViewOfFile, (u64[]){a + 11, 2}) && last_error == 487);
    CHECK(!section_api(ApiFlushViewOfFile, (u64[]){a + 12, 0}) && last_error == 487);
    CHECK(section_api(ApiFlushViewOfFile, (u64[]){a + 11, 0}));
    Message overflow = {.op = FlushSection, .value = 1, .a = 2, .b = ~0u};
    object_request(0, &overflow);
    CHECK(!overflow.value && overflow.error == 487);
    CHECK(section_api(ApiUnmapViewOfFile, &a));
    CHECK(mapped_file(files, 0));
    CHECK(!section_api(ApiFlushViewOfFile, (u64[]){a, 0}) && last_error == 487);
    release_all(0);
    CHECK(!mapped_file(files, 0) && !disk_path_operation(&del) && !file_count);
}
static void full_sections(void) {
    const u8 local[] = "Local\\\x93\xfa\x96\x7b";
    const u16 japanese[] = u"日本";
    memcpy(access_at(STACK, sizeof local, W), local, sizeof local);
    memcpy(access_at(STACK + 64, sizeof japanese, W), japanese, sizeof japanese);
    u64 h = section_api(ApiCreateFileMappingA, (u64[]){~0ul, 0, 4, 0, ViewStep, STACK});
    CHECK(h && !last_error);
    u64 same = section_api(ApiOpenFileMappingW, (u64[]){4, 0, STACK + 64});
    CHECK(same && lookup(0, h)->section == lookup(0, same)->section);
    u64 preferred = VIEW_BASE + (ViewCount - 1) * ViewStep;
    u64 at[] = {h, 2, 0, 0, 0, preferred};
    CHECK(section_api(ApiMapViewOfFileEx, at) == preferred);
    CHECK(!section_api(ApiMapViewOfFileEx, at) && last_error == 487);
    at[5]++;
    CHECK(!section_api(ApiMapViewOfFileEx, at) && last_error == 487);
    at[5] = VIEW_BASE + VIEW_SPAN;
    CHECK(!section_api(ApiMapViewOfFileEx, at) && last_error == 487);
    at[5] = 0;
    at[0] = same;
    CHECK(!section_api(ApiMapViewOfFileEx, at) && last_error == 5);
    at[1] = 4;
    u64 alias = section_api(ApiMapViewOfFile, at);
    CHECK(alias == VIEW_BASE);
    release(lookup(0, h));
    release(lookup(0, same));
    u8 value = 0xda;
    copy_buffer(preferred + ViewStep - 1, &value, 1, W);
    value = 0;
    copy_buffer(alias + ViewStep - 1, &value, 1, R);
    CHECK(value == 0xda);
    CHECK(section_api(ApiUnmapViewOfFile, &preferred));
    CHECK(section_api(ApiUnmapViewOfFile, &alias));
    // Reuse the same slot twice. Rounding up and then growing it must
    // expose neither old bytes nor bytes from any other section.
    for (unsigned size = 1; size <= ViewStep; size += ViewStep - 1) {
        Message m = {.op = CreateSection, .a = 4, .b = size};
        object_request(0, &m);
        CHECK(m.value);
        Section *s = lookup(0, m.value)->section;
        CHECK(s->size == (size == 1 ? ViewPage : ViewStep));
        for (unsigned i = 0; i < s->size; i++)
            CHECK(!s->bytes[i]);
        s->bytes[0] = 0xd8;
        Message bad = {.op = MapSection, .value = m.value, .a = 2, .c = ViewCount + 1};
        object_request(0, &bad);
        CHECK(!bad.value && bad.error == 487 && s->refs == 1);
        release(lookup(0, m.value));
    }
    Message excessive = {.op = CreateSection, .a = 4, .b = ViewStep + 1};
    object_request(0, &excessive);
    CHECK(!excessive.value && excessive.error == 87);
    Message bad = {.op = CreateSection, .a = 4, .b = 1, .c = NtSectionRights | 8};
    object_request(0, &bad);
    CHECK(!bad.value && bad.error == 87);
    Message read = {.op = CreateSection, .a = 4, .b = ViewStep, .c = NtSectionRights | 4};
    object_request(0, &read);
    CHECK(read.value && lookup(0, read.value)->rights == 4);
    Message write = {.op = MapSection, .value = read.value, .a = 2};
    object_request(0, &write);
    CHECK(!write.value && write.error == 5);
    release(lookup(0, read.value));
}
void boot(void) {
    static u8 code[Page];
    exe = (Module){.bytes = code, .va = 0x10000, .modes = {R | X}};
    static SectionStore pages;
    section_store = &pages;
    view_access = section_access;
    view_end = end_access;
    Message open = {.op = CreateSection, .a = 4, .b = 4096, .n = 2, .data = {'z', 0}};
    object_request(0, &open);
    CHECK(open.value == FirstFile);
    u64 args[5] = {open.value, 2, 0, 0, 0};
    u64 base = section_api(ApiMapViewOfFile, args);
    CHECK(base == VIEW_BASE);
    Message peer = {.op = FindSection, .a = 2, .n = 2, .data = {'z', 0}};
    object_request(1, &peer);
    CHECK(peer.value == FirstFile);
    Message map = {.op = MapSection, .value = peer.value, .a = 4, .b = 16};
    object_request(1, &map);
    CHECK(map.value == 1 && map.a == 16 && map.b == 1);
    Message held = {.value = map.value, .a = 12, .n = 5};
    CHECK(!acquire_view(1, &held, 1));
    held.n = 4;
    CHECK(acquire_view(1, &held, 1));
    Message second = {.value = 1, .n = 8};
    CHECK(!acquire_view(0, &second, 1));
    Message store = {.value = map.value, .n = 4};
    CHECK(!finish_view(0, &store) && !finish_view(1, &store));
    store.n = 0;
    CHECK(finish_view(1, &store) && !finish_view(1, &store));
    map = (Message){.op = MapSection, .value = peer.value, .a = 2};
    object_request(1, &map);
    CHECK(map.value == 2);
    held = (Message){.value = map.value, .n = 4, .a = 4092};
    CHECK(acquire_view(1, &held, 1));
    store = (Message){.value = map.value, .n = 3, .a = 2};
    CHECK(!finish_view(1, &store));
    store.a = 0;
    CHECK(finish_view(1, &store));
    // LDAXR, a competing write of identical bytes, then STLXR.
    reg[8] = reg[3] = base;
    reg[10] = 45;
    arm = 1;
    one(0xc85ffd09, 4);
    CHECK(reg[9] == 0 && exclusive_bytes == 8);
    held = (Message){.value = map.value, .n = 8};
    CHECK(acquire_view(1, &held, 1));
    store = (Message){.value = map.value, .n = 8};
    CHECK(finish_view(1, &store));
    one(0xc80bfd0a, 4);
    CHECK(reg[11] == 1 && !exclusive_bytes);
    one(0xc85ffd09, 4);
    one(0xc80bfd0a, 4);
    CHECK(!reg[11]);
    arm = 0;
    reg[1] = 4;
    one(0x0bc10ff0, 4);
    CHECK(reg[1] == 45);
    u8 bytes[40] = {0};
    copy_buffer(base, bytes, sizeof bytes, R);
    CHECK(decode(bytes, 8) == 49);
    for (unsigned i = 0; i < 40; i++)
        bytes[i] = i + 1;
    copy_buffer(base + 4056, bytes, 40, W);
    Section *s = views[1][map.value - 1].section;
    CHECK(s->bytes[4095] == 40 && s->bytes[4056] == 1);
    arm = 1;
    reg[31] = base + 3968;
    encode(vectors[1], 8, 1);
    encode(vectors[1] + 8, 8, 3);
    one(0xad0307e1, 4); // stp q1,q1 at the end of the shared page
    CHECK(decode(s->bytes + 4064, 8) == 1 && decode(s->bytes + 4088, 8) == 3);
    one(0xad4317e4, 4);
    CHECK(decode(vectors[4], 8) == 1 && decode(vectors[5] + 8, 8) == 3);
    // No partial commit if the full 64-byte store would cross the view.
    reg[0] = base + 4056;
    handler_count = 1;
    one(0x4c9f201f, 4);
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 1 && reg[0] == base + 4056);
    CHECK(s->bytes[4056] == 1 && decode(s->bytes + 4064, 8) == 1);
    handler_count = pending_trap = 0;
    for (unsigned i = 0; i < 64; ++i)
        vectors[(31 + i / 16) & 31][i % 16] = i + 1;
    reg[0] = base + 4032;
    one(0x4c9f201f, 4);
    CHECK(reg[0] == base + 4096);
    for (unsigned i = 0; i < 64; ++i)
        CHECK(s->bytes[4032 + i] == i + 1);
    arm = 0;
    reg[6] = base + 4095;
    reg[7] = base + 3;
    reg[1] = 1;
    one(0xa4f3, 2);
    CHECK(!reg[1] && s->bytes[3] == 64);
    reg[6] = base + 3;
    reg[7] = base + 4095;
    one(0xa6, 1);
    CHECK(zero && !carry);
    Message oversized = {.value = map.value, .n = 33};
    CHECK(!acquire_view(1, &oversized, 1));
    // Release while holding a grant. No old view may outlive its owner.
    CHECK(acquire_view(1, &held, 1));
    release_all(1);
    CHECK(!grant.owner && !acquire_view(1, &held, 1) && s->refs == 2);
    release(lookup(0, open.value));
    CHECK(s->refs == 1 && !s->handles && !s->name.ch[0]);
    args[0] = base;
    CHECK(section_api(ApiUnmapViewOfFile, args) && !s->refs);
    CHECK(!section_api(ApiUnmapViewOfFile, args) && last_error == 487);
    open = (Message){.op = FindSection, .a = 4, .n = 2, .data = {'z', 0}};
    object_request(0, &open);
    CHECK(!open.value && open.error == 2);
    open = (Message){.op = CreateSection, .a = 2, .b = 4096, .n = 2, .data = {'z', 0}};
    object_request(0, &open);
    CHECK(open.value && lookup(0, open.value)->section->bytes[4095] == 0);
    args[0] = open.value;
    CHECK(!section_api(ApiMapViewOfFile, args) && last_error == 5);
    release_all(0);
    full_sections();
    file_views();
    quit(0);
}
