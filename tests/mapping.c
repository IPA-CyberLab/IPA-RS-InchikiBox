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
            quit(__LINE__);                                                                        \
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
static void name_argument(Message *m, u64 path) {
    (void)m;
    (void)path;
    quit(253);
}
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
void boot(void) {
    static u8 code[Page];
    exe = (Module){.bytes = code, .va = 0x10000, .modes = {R | X}};
    view_access = section_access;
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
    quit(0);
}
