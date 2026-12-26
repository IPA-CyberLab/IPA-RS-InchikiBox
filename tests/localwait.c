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
#include "../src/thread.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
#define SYNC(f, ...) local_sync_api(Api##f, (u64[]){__VA_ARGS__, 0, 0, 0})
static u8 stacks[3 * STRIDE];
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
void boot(void) {
    thread_count = 4;
    thread_memory = 15;
    extra_stack = stacks;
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
    wait_words();
    begin_again();
    quit(0);
}
