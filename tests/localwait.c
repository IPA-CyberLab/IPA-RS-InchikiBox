// Drive the real scheduler state transitions without depending on wall time.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 n) {
    say(s);
    hex(n);
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/ipc.h"
#include "../src/view.h"
#include "../src/flags.h"
#include "../src/context.h"
#include "../src/unwind.h"
#include "../src/pe.h"
#include "../src/heap.h"
#include "../src/nls.h"
#include "../src/textarg.h"
#include "../src/thread.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            fail("local wait line", __LINE__);                                                     \
    } while (0)
#define SYNC(f, ...) local_sync_api(Api##f, (u64[]){__VA_ARGS__, 0, 0, 0})
static u8 stacks[3 * STRIDE];
// The program counter and all scalar, SIMD and FP state survive APC
// dispatch, even when a handler enters a second alertable wait.
static void apc_stack(void) {
    static u8 code[Page];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    ApcQueue *q = &apcs[0];
    u64 cookie = 0x55667788654321ul;
    for (unsigned a = 0; a < 2; a++) {
        arm = a;
        u64 top = STACK + StackSize;
        reg[arm ? 31 : 4] = top;
        pc = exe.va + 100;
        fpu = (FloatState){.mxcsr = 0x1f80,
                           .fpcr = 0x800000,
                           .fpsr = 0x8000000,
                           .control = 0x67f,
                           .status = 0x2831,
                           .occupied = 0x20};
        fpu.st[5][9] = 0x81;
        reg[0] = WaitIoCompletion;
        reg[10] = 42;
        vectors[2][6] = 99;
        auxiliary = parity = negative = zero = carry = overflow = 1;
        CHECK(!queue_apc(0, ~1ul, 0) && last_error == 87);
        CHECK(!queue_apc(exe.va, 0, 0) && last_error == 6);
        CHECK(!queue_apc(exe.va, ThreadHandle + 4, 0) && last_error == 6);
        if (arm)
            CHECK(!queue_apc(exe.va + 1, ~1ul, 0) && last_error == 87);
        CHECK(queue_apc(exe.va, ~1ul, cookie));
        CHECK(!has_apc(0) && has_apc(1) && !q->deliver);
        CHECK(alert_apc() == WaitIoCompletion && q->deliver);
        start_apc();
        CHECK(q->depth == 1 && !q->count && !q->deliver && pc == exe.va);
        CHECK((arm ? reg[0] : reg[1]) == cookie);
        CHECK(arm ? (reg[30] == APC_RETURN && !(reg[31] & 15))
                  : (load(reg[4], 8) == APC_RETURN && (reg[4] & 15) == 8));
        u64 first_sp = reg[arm ? 31 : 4];
        pc = exe.va + 104;
        reg[10] = 51;
        vectors[2][6] = 38;
        fpu = (FloatState){0};
        negative = zero = carry = overflow = auxiliary = parity = 0;
        u64 block = 0x1234567800000120ul;
        CHECK(apc_space(q, exe.va + 4));
        append_apc(q, (UserApc){exe.va + 4, 38, 16513, block});
        reg[0] = alert_apc();
        start_apc();
        CHECK(q->depth == 2 && pc == exe.va + 4 && reg[arm ? 31 : 4] < first_sp);
        CHECK((arm ? reg[0] : reg[1]) == 38);
        CHECK((arm ? reg[1] : reg[2]) == 16513);
        CHECK((arm ? reg[2] : reg[8]) == block);
        reg[10] = 83;
        vectors[2][6] = 77;
        if (!arm)
            reg[4] += 8;
        finish_apc();
        CHECK(q->depth == 1 && reg[10] == 51 && vectors[2][6] == 38);
        CHECK(pc == exe.va + 104 && reg[arm ? 31 : 4] == first_sp);
        if (!arm)
            reg[4] += 8;
        finish_apc();
        CHECK(!q->depth && !q->deliver && pc == exe.va + 100 && reg[arm ? 31 : 4] == top);
        CHECK(reg[0] == WaitIoCompletion && reg[10] == 42 && vectors[2][6] == 99);
        CHECK(fpu.mxcsr == 0x1f80 && fpu.fpcr == 0x800000 && fpu.fpsr == 0x8000000);
        CHECK(fpu.control == 0x67f && fpu.status == 0x2831 && fpu.occupied == 0x20 &&
              fpu.st[5][9] == 0x81);
        CHECK(negative && zero && carry && overflow && auxiliary && parity);
        for (unsigned i = 0; i < ApcLimit; i++)
            CHECK(queue_apc(exe.va, ~1ul, i));
        CHECK(!queue_apc(exe.va, ~1ul, 77) && last_error == 8);
        reg[0] = alert_apc();
        start_apc();
        for (unsigned i = 0; i < ApcLimit; i++) {
            CHECK(q->depth == 1 && q->count == ApcLimit - i - 1);
            CHECK(reg[arm ? 0 : 1] == i && !q->deliver);
            if (!arm)
                reg[4] += 8;
            finish_apc();
        }
        CHECK(!q->deliver && !q->depth && !q->count);
    }
    arm = 0;
}
// Exercise an actual scheduling decision in both directions. Do not
// rely on the host scheduler to report whether another thread ran.
static void yield_results(void) {
    thread_count = 2;
    threads[0].started = threads[1].started = 1;
    threads[1].state = Suspended;
    reg[0] = request_yield(ReportNtYield);
    schedule();
    CHECK(running == 0 && reg[0] == NtNoYield);
    threads[1].state = Runnable;
    reg[0] = request_yield(ReportNtYield);
    schedule();
    CHECK(running == 1 && threads[0].regs[0] == 0);
    reg[0] = schedule_api(ApiSwitchToThread, 0);
    schedule();
    CHECK(running == 0 && threads[1].regs[0] == 1);
    threads[1].state = Terminated;
    reg[0] = schedule_api(ApiSwitchToThread, 0);
    schedule();
    CHECK(running == 0 && !reg[0]);
    threads[1] = (GuestThread){0};
    thread_count = 4;
}
static void wait_words(void) {
    u64 a = STACK + 3200, b = a + 8, args[] = {a, b, 8, 0xffffffffu};
    save(a, 8, 0xff00000000000001ul);
    save(b, 8, 1);
    CHECK(address_api(ApiWaitOnAddress, args) == 1);
    save(b, 8, load(a, 8));
    const unsigned order[] = {3, 1, 2};
    for (unsigned j = 0; j < 3; j++) {
        running = order[j];
        address_api(ApiWaitOnAddress, args);
        CHECK(threads[running].state == Blocked);
    }
    running = 0;
    address_api(ApiWakeByAddressAll, &b);
    CHECK(threads[3].state == Blocked && threads[1].state == Blocked &&
          threads[2].state == Blocked);
    address_api(ApiWakeByAddressSingle, &a);
    CHECK(threads[3].state == Runnable && threads[3].regs[0] == 1 && threads[1].state == Blocked &&
          threads[2].state == Blocked);
    finish_address_wait(2, 1);
    CHECK(!threads[2].regs[0] && load(TEB_AT(2) + 0x68, 4) == 1460);
    address_api(ApiWakeByAddressAll, &a);
    CHECK(threads[1].state == Runnable && threads[1].regs[0] == 1 && !threads[2].regs[0]);
    // Native and Win32 callers share FIFO order, but their results and
    // last-error handling remain specific to the interface that blocked.
    running = 1;
    save(TEB + 0x68, 4, 77);
    enqueue_address(a);
    block_deadline(LOCAL_WAIT, 0, ~0ul, 1);
    running = 3;
    address_api(ApiWaitOnAddress, args);
    running = 2;
    save(TEB + 0x68, 4, 88);
    enqueue_address(a);
    block_deadline(LOCAL_WAIT, 0, 9, 1);
    running = 0;
    address_api(ApiWakeByAddressSingle, &a);
    CHECK(!threads[1].regs[0] && threads[1].state == Runnable && !threads[1].native_wait);
    CHECK(threads[3].state == Blocked && threads[2].state == Blocked);
    finish_address_wait(2, 1);
    CHECK(threads[2].regs[0] == WaitTimedOut && !threads[2].native_wait);
    CHECK(load(TEB_AT(1) + 0x68, 4) == 77 && load(TEB_AT(2) + 0x68, 4) == 88);
    wake_address(a, 0);
    CHECK(threads[3].state == Runnable && threads[3].regs[0] == 1);
}
static void begin_again(void) {
    u64 p = STACK + 3304, pending = p + 8, out = p + 16;
    u64 args[] = {p, 0, pending, out};
    running = 0;
    CHECK(once_api(ApiInitOnceBeginInitialize, args) && load(pending, 4) == 1);
    running = 2;
    threads[2].regs[0] = p;
    once_api(ApiInitOnceBeginInitialize, args);
    running = 1;
    once_api(ApiInitOnceBeginInitialize, args);
    CHECK(threads[1].state == Blocked && threads[2].state == Blocked);
    running = 0;
    CHECK(!complete_once(p, 0, 5) && last_error == 87);
    CHECK(complete_once(p, 4, 0));
    CHECK(threads[1].state == Blocked && threads[2].state == Runnable && threads[2].regs[0] == p);
    running = 2;
    CHECK(once_api(ApiInitOnceBeginInitialize, args) && load(pending, 4) == 1);
    CHECK(complete_once(p, 0, 0x4040));
    CHECK(threads[1].state == Runnable);
    running = 1;
    CHECK(once_api(ApiInitOnceBeginInitialize, args) && !load(pending, 4) &&
          load(out, 8) == 0x4040);
}
static unsigned free_calls, test_slot;
static u64 slot_callback(u64 target, u64 data, u64 b, u64 c, u64 d) {
    CHECK(target == exe.va && data && !b && !c && !d);
    CHECK(!thread_api(ApiFlsFree, test_slot, 0) && last_error == 170);
    CHECK(!thread_api(ApiFlsSetValue, test_slot, 33) && last_error == 170);
    free_calls |= (unsigned)data;
    return 0;
}
static void fiber_lifetime(void) {
    u32 ids[FlsCapacity];
    invoke_destructor = slot_callback;
    for (unsigned i = 0; i < FlsCapacity; i++) {
        ids[i] = thread_api(ApiFlsAlloc, exe.va, 0);
        CHECK(ids[i] != ~0u && !thread_api(ApiFlsGetValue, ids[i], 0));
    }
    CHECK(thread_api(ApiFlsAlloc, 0, 0) == ~0u && last_error == 8);
    test_slot = ids[0];
    for (running = 0; running < thread_count; running++)
        CHECK(thread_api(ApiFlsSetValue, test_slot, 1u << running));
    running = 1;
    retire_fiber();
    CHECK(free_calls == 2 && !thread_api(ApiFlsGetValue, test_slot, 0));
    CHECK(thread_api(ApiFlsSetValue, test_slot, 0));
    running = 0;
    CHECK(thread_api(ApiFlsGetValue, test_slot, 0) == 1);
    CHECK(thread_api(ApiFlsFree, test_slot, 0) && free_calls == 15);
    CHECK(!thread_api(ApiFlsFree, test_slot, 0) && last_error == 87);
    CHECK(!thread_api(ApiFlsSetValue, test_slot, 7) && last_error == 87);
    CHECK(thread_api(ApiFlsAlloc, 0, 0) == test_slot);
    for (running = 0; running < thread_count; running++) {
        CHECK(!thread_api(ApiFlsGetValue, test_slot, 0) && !last_error);
    }
    running = 0;
    for (unsigned i = 0; i < FlsCapacity; i++)
        CHECK(thread_api(ApiFlsFree, ids[i], 0));
    arm = 1;
    CHECK(thread_api(ApiFlsAlloc, exe.va + 1, 0) == ~0u && last_error == 87);
    arm = 0;
    invoke_destructor = 0;
}
static void suspension_checks(void) {
    u64 peer = ThreadHandle + 4;
    thread_count = 2;
    running = 0;
    threads[1] = (GuestThread){.open = 1, .started = 1, .state = Blocked, .waiting_on = WATCH_WAIT};
    for (unsigned i = 0; i < 127; i++)
        CHECK(suspension_change(ApiSuspendThread, peer) == i);
    CHECK(suspension_change(ApiSuspendThread, peer) == 0xffffffffu && last_error);
    CHECK(threads[1].suspensions == 127);
    resume_wait(threads + 1, 1);
    CHECK(threads[1].state == Runnable && threads[1].suspensions == 127);
    CHECK(next_runnable() == 0);
    for (unsigned i = 127; i; i--)
        CHECK(suspension_change(ApiResumeThread, peer) == i);
    CHECK(!suspension_change(ApiResumeThread, peer) && next_runnable() == 1);
    threads[1] = (GuestThread){0};
    thread_count = 1;
    yield_thread = priority_cooldown = last_error = 0;
}
static void thread_copy_lifetime(void) {
    u64 args[] = {~0ul, ~1ul, ~0ul, STACK, ThreadQueryInfo, 0, 0};
    CHECK(duplicate_thread(args));
    u64 handle = load(STACK, 8);
    CHECK(thread_object(handle) == threads && thread_permits(handle, ThreadQueryLimited));
    CHECK(!thread_permits(handle, ThreadWriteContext));
    CHECK(try_wait(1, 0, handle, 0, 0, 0) == WaitFailed && last_error == 5);
    CHECK(!queue_apc(0, handle, 0) && last_error == 5);
    CHECK(!guest_thread_context(ApiSetThreadContext, &handle) && last_error == 5);
    CHECK(suspension_change(ApiSuspendThread, handle) == ~0u && last_error == 5);
    CHECK(!thread_priority(ApiSetThreadPriority, handle, -1) && last_error == 5);
    u64 attr[] = {handle, ProtectClose, ProtectClose};
    CHECK(thread_attributes(attr, 1) && !close_thread(handle) && last_error == 6);
    attr[2] = 0;
    CHECK(thread_attributes(attr, 1));
    args[1] = handle;
    args[4] = ThreadWriteContext;
    args[6] = 1; // close source even if the requested rights are rejected
    CHECK(!duplicate_thread(args) && last_error == 5 && !thread_object(handle));
    CHECK(!close_thread(handle) && last_error == 6);
    args[1] = ~1ul;
    args[6] = 2;
    args[5] = 1;
    CHECK(!duplicate_thread(args) && last_error == 50);
    args[5] = 0;
    u64 live[OpenCount];
    for (unsigned i = 0; i < OpenCount; i++) {
        CHECK(duplicate_thread(args));
        live[i] = load(STACK, 8);
        CHECK(live[i] != handle && thread_object(live[i]) == threads);
    }
    CHECK(!duplicate_thread(args) && last_error == 4 && !thread_object(handle));
    CHECK(!thread_object(live[0] + 1) && !thread_object(live[0] + (1ul << 32)));
    for (unsigned i = 0; i < OpenCount; i++)
        CHECK(close_thread(live[i]));
    CHECK(!thread_object(handle));
    last_error = 0;
}
static void thread_name_lifetime(void) {
    static u8 storage[3 * 65536];
    pool = storage;
    heap_capacity = 16;
    u64 name = STACK + 128, out = STACK + 256;
    save(name, 8, 0x4eac6771); // 東京
    last_error = 30;
    CHECK(thread_description(ApiSetThreadDescription, ~1ul, name) == 0x10000000u);
    CHECK(thread_description(ApiGetThreadDescription, ~0ul, out) == 0xd0000024u);
    CHECK(thread_description(ApiGetThreadDescription, 0, out) == 0xd0000008u);
    CHECK(!load(out, 8) && last_error == 30);
    u64 old = threads[0].description;
    CHECK(old && block_count == 1 && !resolve_address(old, 2, R, OptionalRead));
    save(name, 4, 0x99c55927);
    CHECK((int)thread_description(ApiSetThreadDescription, ~1ul, name) < 0);
    CHECK(threads[0].description == old && block_count == 1);
    save(out, 8, ~0ul);
    CHECK((int)thread_description(ApiGetThreadDescription, ~1ul, out) < 0);
    CHECK(!load(out, 8) && block_count == 1);
    heap_capacity = sizeof storage;
    CHECK((int)thread_description(ApiGetThreadDescription, ~1ul, out) >= 0);
    u64 copy = load(out, 8);
    CHECK(copy && load(copy, 4) == 0x4eac6771 && !load(copy + 4, 2));
    CHECK(!heap_api(ApiLocalFree, &copy));
    Block *long_name = allocate(65536, PlainHeap);
    CHECK(long_name);
    u64 text = long_name->handle;
    for (unsigned i = 0; i < 65532; i += 2)
        save(text + i, 2, 0x5b57);
    CHECK((int)thread_description(ApiSetThreadDescription, ~1ul, text) >= 0);
    CHECK(block_count == 2 && thread_name_block(threads)->size == 65534);
    save(text + 65532, 2, 1);
    CHECK((int)thread_description(ApiSetThreadDescription, ~1ul, text) < 0);
    CHECK(thread_name_block(threads)->size == 65534);
    discard(by_handle(text));
    // The next allocation goes before the original and moves its metadata.
    CHECK((int)thread_description(ApiGetThreadDescription, ~1ul, out) >= 0);
    copy = load(out, 8);
    CHECK(copy && load(copy + 65530, 4) == 0x5b57);
    save(name, 2, 0);
    CHECK((int)thread_description(ApiSetThreadDescription, ~1ul, name) >= 0);
    CHECK(!threads[0].description && load(copy, 2) == 0x5b57);
    CHECK(!heap_api(ApiLocalFree, &copy) && !block_count && !heaps[0].used);
    thread_count = 2;
    threads[1] = (GuestThread){.open = 1, .state = Suspended};
    u32 tid = thread_id(1);
    CHECK(!open_thread(0, 0, tid) && last_error == 5);
    CHECK(!open_thread(ThreadQueryInfo, 1, tid) && last_error == 50);
    CHECK(!open_thread(1u << 31, 0, tid) && last_error == 50);
    CHECK(!open_thread(ThreadQueryInfo, 0, guest_tid(process_id + 4, 1)) && last_error == 87);
    CHECK(close_thread(ThreadHandle + 4));
    CHECK(!thread_object(ThreadHandle + 4));
    u64 writer = open_thread(ThreadSetInfo, 0, tid), reader = open_thread(ThreadQueryInfo, 0, tid);
    CHECK(writer && reader && writer != reader);
    CHECK(thread_permits(writer, ThreadSetLimited) && !thread_permits(writer, ThreadQueryLimited));
    CHECK(thread_permits(reader, ThreadQueryLimited) && !thread_permits(reader, CanWait));
    save(name, 4, 0x6c34);
    CHECK(thread_description(ApiSetThreadDescription, reader, name) == 0xd0000022u);
    CHECK(thread_description(ApiGetThreadDescription, writer, out) == 0xd0000022u);
    CHECK((int)thread_description(ApiSetThreadDescription, writer, name) >= 0);
    CHECK(close_thread(writer));
    CHECK(!thread_object(writer));
    threads[1].state = Terminated;
    release_thread_name(threads + 1);
    CHECK(threads[1].description && block_count == 1);
    u64 another = open_thread(CanWait, 0, tid);
    CHECK(another && thread_object(another) == threads + 1);
    CHECK(close_thread(reader) && block_count == 1);
    CHECK(close_thread(another) && !block_count && !heaps[0].used);
    CHECK(!open_thread(ThreadQueryLimited, 0, tid) && last_error == 87);
    threads[1] = (GuestThread){0};
    thread_count = 1;
    last_error = 0;
    heap_capacity = HeapBytes;
    pool = 0;
}
static ThreadTimes fake_worker;
static unsigned samples;
static int sample_clock(ThreadTimes *value) {
    ++samples;
    *value = fake_worker;
    return 1;
}
static u64 wall_sample;
static u64 time_probe(int local) {
    CHECK(!local);
    return wall_sample;
}
static void thread_accounting(void) {
    u64 p = STACK + 2048;
    u8 old[32];
    memcpy(old, access_at(p, sizeof old, R), sizeof old);
    u64 args[] = {~1ul, p, p + 8, p + 16, p + 24};
    read_worker_times = sample_clock;
    read_guest_time = time_probe;
    fake_worker = (ThreadTimes){500, 0, 17, 120};
    CHECK(!thread_time_requested && !incomplete_times);
    last_error = 47;
    CHECK(schedule_api(ApiGetThreadTimes, args) && last_error == 47);
    CHECK(load(p, 8) == 500 && !load(p + 8, 8));
    CHECK(load(p + 16, 8) == 17 && load(p + 24, 8) == 120 && samples == 1);
    wall_sample = 572;
    mark_thread_time(1, 0);
    fake_worker.kernel = 23;
    fake_worker.user = 125;
    charge_thread_time();
    CHECK(thread_times[0].kernel == 23 && thread_times[0].user == 125);
    running = 1;
    fake_worker.kernel = 26;
    fake_worker.user = 185;
    CHECK(schedule_api(ApiGetThreadTimes, args));
    CHECK(load(p, 8) == 572 && load(p + 16, 8) == 3 && load(p + 24, 8) == 60);
    // A coarse sample below the previous high water must not wrap.
    fake_worker.kernel = 25;
    CHECK(schedule_api(ApiGetThreadTimes, args) && load(p + 16, 8) == 3);
    fake_worker.kernel = 28;
    fake_worker.user = 187;
    wall_sample = 651;
    mark_thread_time(1, 1);
    charge_thread_time();
    threads[1].state = Terminated;
    threads[1].open = 1;
    running = 0;
    args[0] = ThreadHandle + 4;
    fake_worker.user = 251;
    CHECK(schedule_api(ApiGetThreadTimes, args));
    CHECK(load(p, 8) == 572 && load(p + 8, 8) == 651);
    CHECK(load(p + 16, 8) == 5 && load(p + 24, 8) == 62);
    CHECK(thread_times[0].user == 189 && thread_times[0].kernel == 23);
    args[4] = 0;
    CHECK(!schedule_api(ApiGetThreadTimes, args) && last_error == 87);
    args[4] = p + 24;
    save(p, 8, 73);
    unsigned before = samples;
    thread_time_requested = 0;
    charge_thread_time();
    CHECK(incomplete_times && samples == before);
    CHECK(!schedule_api(ApiGetThreadTimes, args) && last_error == 50 && load(p, 8) == 73);
    CHECK(samples == before);
    memcpy(access_at(p, sizeof old, W), old, sizeof old);
    memset(thread_times, 0, sizeof thread_times);
    previous_kernel = previous_user = 0;
    incomplete_times = thread_time_requested = 0;
    threads[1] = (GuestThread){0};
    last_error = 0;
    read_worker_times = 0;
    read_guest_time = 0;
}
// A speculative string probe, an instruction fetch or a different
// thread must never consume the owner's one-shot emergency area.
static void stack_protection(void) {
    handler_count = 1;
    for (unsigned i = 0; i < 2; i++) {
        running = i;
        guarantees[i] = (StackGuarantee){2 * Page, 0};
        refresh_stack_limit(i);
        u64 edge = stack_floor(i), guard = edge - 8, teb = TEB_AT(i);
        CHECK(edge == stack_allocation(i) + 3 * Page && load(teb + 16, 8) == edge);
        CHECK(!resolve_address(guard, 8, R, OptionalRead) && !pending_trap);
        CHECK(!resolve_address(guard, 1, X, 1) && pending_trap == GuestAccess);
        pending_trap = 0;
        running = i ^ 1;
        CHECK(!resolve_address(guard, 8, W, 1) && pending_trap == GuestAccess);
        pending_trap = 0;
        running = i;
        CHECK(!resolve_address(edge - Page - 1, 1, W, 1) && pending_trap == GuestAccess);
        pending_trap = 0;
        CHECK(!guarantees[i].tripped && load(teb + 16, 8) == edge);
        CHECK(!resolve_address(guard, 8, W, 1) && pending_trap == GuestStackOverflow);
        CHECK(access_parameters[0] == 1 && access_parameters[1] == guard);
        pending_trap = 0;
        CHECK(guarantees[i].tripped && load(teb + 16, 8) == stack_allocation(i));
        CHECK(resolve_address(guard, 8, W, 1) && !pending_trap);
        guarantees[i] = (StackGuarantee){0};
        refresh_stack_limit(i);
    }
    handler_count = running = 0;
}
static void wait_registration(void) {
    // Supply just one response. An extra Timestamp request cannot be
    // answered after the reply pipe closes.
    const u64 end = 0x1234567887654321ul;
    GuestThread before = threads[0];
    u32 previous = last_error;
    for (unsigned signal = 0; signal < 2; ++signal) {
        CHECK(!call(Pipe2, requests, 0, 0) && !call(Pipe2, replies, 0, 0));
        Message reply = {.op = signal ? SignalWait : BeginWait,
                         .value = WaitTimedOut,
                         .b = (u32)end,
                         .c = end >> 32,
                         .error = 17};
        CHECK(packet(Write, replies[1], &reply, 1) && !call(Close, replies[1], 0, 0));
        u64 args[] = {FirstFile + 1, FirstFile, 37, 0};
        CHECK(!wait_objects(signal ? ApiSignalObjectAndWait : ApiWaitForSingleObject,
                            args + !signal));
        CHECK(threads[0].state == Blocked && threads[0].until == end &&
              threads[0].waiting_on == WAIT_SET_BASE && yield_thread && last_error == 17);
        Message request;
        CHECK(!call(Close, requests[1], 0, 0) && packet(Read, requests[0], &request, 0));
        CHECK(request.op == reply.op && !request.a && !request.b && request.c == RetainSet &&
              request.wait_ms == 37 && request.value == (signal ? FirstFile + 1 : 0) &&
              request.n == 4 && decode(request.data, 4) == FirstFile);
        u8 extra;
        CHECK(!call(Read, requests[0], &extra, 1) && !call(Close, requests[0], 0, 0) &&
              !call(Close, replies[0], 0, 0));
        threads[0] = before;
        yield_thread = 0;
        last_error = previous;
    }
    requests[0] = requests[1] = replies[0] = replies[1] = 0;
}
// Queue exactly three real pipe responses. A scheduler which skips too
// much, polls too early or invents a wakeup fails without wall-clock races.
static void timed_scheduler(void) {
    GuestThread before[3] = {threads[0], threads[1], threads[2]};
    unsigned old_count = thread_count;
    unsigned old_memory = thread_memory;
    u8 *old_stack = extra_stack;
    thread_memory = 7;
    extra_stack = stacks;
    const u64 end = 0x1234567887654321ul;
    for (unsigned a = 0; a < 2; ++a) {
        arm = a;
        thread_count = 3;
        threads[0] = (GuestThread){.started = 1};
        threads[1] = (GuestThread){.started = 1, .state = Blocked,
                                  .waiting_on = WAIT_SET_BASE + 1, .until = end};
        threads[2] = (GuestThread){.started = 1, .state = Blocked,
                                  .waiting_on = CONTROL_WAIT, .until = ~0ul};
        running = 0;
        u32 flag = 1;
        poll_permission = &flag;
        idle_waits = 0;
        CHECK(!call(Pipe2, requests, 0, 0) && !call(Pipe2, replies, 0, 0));
        Message reply = {.op = WaitBatch, .b = TimedPollHint, .n = 8, .inherit = 2};
        CHECK(packet(Write, replies[1], &reply, 1));
        CHECK(packet(Write, replies[1], &reply, 1));
        reply.b = 0;
        reply.value = 1;
        encode(reply.data, 4, WaitTimedOut);
        CHECK(packet(Write, replies[1], &reply, 1) && !call(Close, replies[1], 0, 0));
        schedule();
        CHECK(idle_waits == TIMED_POLL_KEY && threads[1].state == Blocked);
        for (unsigned j = 0; j < TimedPollRechecks; ++j) {
            schedule();
            CHECK(running == 0 && threads[1].state == Blocked);
        }
        CHECK(!timed_probe.left);
        schedule();
        CHECK(timed_probe.left == TimedPollRechecks && threads[1].state == Blocked);
        __atomic_store_n(poll_permission, 0, __ATOMIC_RELEASE);
        schedule();
        CHECK(!idle_waits && running == 1 && threads[1].state == Runnable &&
              reg[0] == WaitTimedOut);
        CHECK(!call(Close, requests[1], 0, 0));
        for (unsigned j = 0; j < 3; ++j) {
            Message request;
            CHECK(packet(Read, requests[0], &request, 0) && request.op == WaitBatch);
            CHECK(request.a == 1 && request.b == 1 && request.inherit == 2 &&
                  expand_system_waits(&request));
            CHECK(request.n == 32 && decode(request.data, 8) == WAIT_SET_BASE + 1 &&
                  decode(request.data + 8, 8) == end);
            CHECK(decode(request.data + 16, 8) == CONTROL_WAIT &&
                  decode(request.data + 24, 8) == ~0ul);
        }
        u8 extra;
        CHECK(!call(Read, requests[0], &extra, 1));
        CHECK(!call(Close, requests[0], 0, 0) && !call(Close, replies[0], 0, 0));
        poll_permission = 0;
    }
    threads[0] = before[0];
    threads[1] = before[1];
    threads[2] = before[2];
    thread_count = old_count;
    thread_memory = old_memory;
    extra_stack = old_stack;
    arm = running = 0;
    requests[0] = requests[1] = replies[0] = replies[1] = 0;
}
static void scheduling_profiles(void) {
    unsigned previous = install_slices;
    for (unsigned slices = 0; slices < 2; ++slices) {
        install_slices = slices ? 8 : 0;
        for (unsigned slot = 0; slot <= Clients; ++slot) {
            select_scheduling_quantum(slot);
            CHECK(quantum == scheduling_quantum && quantum ==
                  (slices && slot == 1 ? 4096 : Quantum));
        }
    }
    install_slices = previous;
    select_scheduling_quantum(0);
}
void boot(void) {
    scheduling_profiles();
    // Context switches also touch process accounting. Keep this fixture
    // separate from the clock-sampling fixtures below.
    long child = call(Clone, 17, 0, 0);
    CHECK(child >= 0);
    if (!child) {
        timed_scheduler();
        quit(0);
    }
    int status;
    CHECK(call(Wait4, child, &status, 0) == child && !status);
    wait_registration();
    suspension_checks();
    thread_copy_lifetime();
    thread_name_lifetime();
    thread_count = 4;
    thread_memory = 15;
    extra_stack = stacks;
    thread_accounting();
    stack_protection();
    apc_stack();
    fiber_lifetime();
    yield_results();
    u64 cs = STACK + 128, cv = STACK + 168, rw = STACK + 176;
    CHECK(!SYNC(InitializeCriticalSectionEx, cs, 4, 2) && last_error == 87);
    CHECK(SYNC(InitializeCriticalSectionEx, cs, 16, 0));
    CHECK(SYNC(SetCriticalSectionSpinCount, cs, 32) == 16);
    SYNC(EnterCriticalSection, cs);
    save(TEB + 0x68, 4, 222);
    SYNC(SleepConditionVariableCS, cv, cs, 0xffffffffu);
    CHECK(threads[0].state == Blocked);
    running = 1;
    SYNC(EnterCriticalSection, cs);
    // The deadline expires under a competing owner. No return from Sleep
    // until we can take the critical section, even after a later WakeAll.
    reacquire_guard(0, 1);
    CHECK(threads[0].state == Blocked && load(TEB_AT(0) + 0x68, 4) == 222);
    SYNC(WakeAllConditionVariable, cv);
    CHECK(threads[0].state == Blocked && threads[0].until == ~0ul);
    SYNC(LeaveCriticalSection, cs);
    CHECK(threads[0].state == Runnable && !threads[0].regs[0]);
    CHECK(load(TEB_AT(0) + 0x68, 4) == 1460 && !SYNC(TryEnterCriticalSection, cs));
    running = 0;
    SYNC(LeaveCriticalSection, cs);
    SYNC(DeleteCriticalSection, cs);
    for (unsigned j = 0; j < 3; j++) {
        running = (j + 1) % 3;
        SYNC(AcquireSRWLockShared, rw);
        SYNC(SleepConditionVariableSRW, cv, rw, 0xffffffffu, 1);
    }
    running = 3;
    SYNC(AcquireSRWLockExclusive, rw);
    SYNC(WakeConditionVariable, cv);
    SYNC(ReleaseSRWLockExclusive, rw);
    CHECK(threads[1].state == Runnable && threads[1].regs[0]);
    CHECK(threads[0].state == Blocked && threads[2].state == Blocked);
    SYNC(WakeAllConditionVariable, cv);
    CHECK(threads[0].state == Runnable && threads[2].state == Runnable);
    CHECK(!SYNC(TryAcquireSRWLockExclusive, rw));
    SYNC(AcquireSRWLockExclusive, rw);
    CHECK(threads[3].state == Blocked);
    for (running = 0; running < 3; running++) {
        CHECK(threads[3].state == Blocked);
        SYNC(ReleaseSRWLockShared, rw);
    }
    CHECK(threads[3].state == Runnable);
    SYNC(ReleaseSRWLockExclusive, rw);
    CHECK(!load(rw, 8));
    // Releasing an idle SRW lock must also free its internal tracking slot.
    for (unsigned i = 0; i < GuardLimit * 2; i++) {
        u64 key = STACK + 512 + 8 * i;
        CHECK(SYNC(TryAcquireSRWLockExclusive, key));
        SYNC(ReleaseSRWLockExclusive, key);
    }
    // Three addresses share a bucket. Remove the middle entry, reuse
    // the slot, and prove the other owners retain the same addresses.
    u64 a = STACK + 16384, b = a + 0x808, c = a + 0x1010;
    CHECK(guard_bucket(a) == guard_bucket(b) && guard_bucket(a) == guard_bucket(c));
    SYNC(InitializeCriticalSection, a);
    SYNC(InitializeCriticalSection, b);
    SYNC(InitializeCriticalSection, c);
    u16 head = *guard_link(a), middle = *guard_link(b), last = *guard_link(c);
    CHECK(head && middle && last && head != middle && middle != last);
    SYNC(EnterCriticalSection, a);
    SYNC(EnterCriticalSection, c);
    SYNC(DeleteCriticalSection, b);
    CHECK(!*guard_link(b) && *guard_link(c) == last);
    SYNC(InitializeCriticalSection, b);
    CHECK(*guard_link(b) == middle && *guard_link(a) == head);
    SYNC(LeaveCriticalSection, c);
    SYNC(LeaveCriticalSection, a);
    SYNC(DeleteCriticalSection, a);
    SYNC(DeleteCriticalSection, b);
    SYNC(DeleteCriticalSection, c);
    CHECK(!*guard_link(c));
    wait_words();
    begin_again();
    quit(0);
}
