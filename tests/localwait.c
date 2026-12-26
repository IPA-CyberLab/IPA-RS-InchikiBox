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
    quit(0);
}
