// INIT_ONCE contains only guest values. The two reserved bits distinguish
// idle, synchronous owner, final context, and competing asynchronous calls.
enum { OnceBusy = 1, OnceDone = 2, OnceAsync = 3, OnceDepth = 8 };
static AddressWait once_waits[ThreadLimit];
typedef struct {
    u64 address, result, return_pc, sp, scratch;
} OnceFrame;
static OnceFrame once_calls[ThreadLimit][OnceDepth];
static unsigned once_depth[ThreadLimit];
static void restart_once(u64 p, int retry) {
    for (;;) {
        unsigned next = ThreadLimit;
        for (unsigned i = 0; i < thread_count; i++)
            if (once_waits[i].address == p &&
                (next == ThreadLimit || once_waits[i].ticket < once_waits[next].ticket))
                next = i;
        if (next == ThreadLimit)
            return;
        GuestThread *t = &threads[next];
        if (t->state != Blocked || t->waiting_on != LOCAL_WAIT)
            fail("initialization wait state", p);
        // Resume at the same import with the original argument registers.
        t->state = Runnable;
        t->waiting_on = t->until = 0;
        once_waits[next] = (AddressWait){0};
        if (retry)
            return;
    }
}
static int complete_once(u64 p, u32 flags, u64 context) {
    if ((flags != 0 && flags != 2 && flags != 4) || (context & 3) || (flags == 4 && context))
        return error(87);
    u64 state = load(p, 8);
    if ((state & 3) == OnceDone || !state)
        return error(31);
    if ((flags == 2) != (state == OnceAsync))
        return error(87);
    if (flags != 2 && state != (4 * (running + 1) + OnceBusy))
        return error(87);
    save(p, 8, flags == 4 ? 0 : context | OnceDone);
    restart_once(p, flags == 4);
    return 1;
}
// Unlike a nested synchronous WndProc, this callback runs in the main
// interpreter loop. It may switch threads or wait on a kernel object.
static void start_once_callback(const u64 *a) {
    if (once_depth[running] == OnceDepth)
        fail("initialization callback depth", running);
    if (arm && (a[1] & 3))
        fail("unaligned initialization callback", a[1]);
    access_at(a[1], arm ? 4 : 1, X);
    u64 sp = reg[arm ? 31 : 4], base = STACK_AT(running);
    if (sp < base + 64 || sp > base + stack_bytes(running))
        fail("initialization callback stack", sp);
    u64 context = sp - (arm ? 16 : 24);
    OnceFrame *f = &once_calls[running][once_depth[running]++];
    *f = (OnceFrame){a[0], a[3], arm ? reg[30] : load(sp, 8), sp, context};
    save(context, 8, 0);
    if (arm) {
        reg[0] = a[0];
        reg[1] = a[2];
        reg[2] = context;
        reg[30] = ONCE_RETURN;
        reg[31] = sp - 16;
    } else {
        reg[1] = a[0];
        reg[2] = a[2];
        reg[8] = context;
        reg[4] = sp - 64;
        save(sp - 64, 8, ONCE_RETURN);
    }
    pc = a[1];
}
static void finish_once_callback(void) {
    if (!once_depth[running])
        fail("no initialization callback", pc);
    OnceFrame f = once_calls[running][--once_depth[running]];
    if (reg[arm ? 31 : 4] != f.sp - (arm ? 16 : 56))
        fail("initialization callback return stack", f.sp);
    int ok = !!(u32)reg[0];
    u64 context = ok ? load(f.scratch, 8) : 0;
    last_error = load(TEB + 0x68, 4);
    if (!complete_once(f.address, ok ? 0 : 4, context))
        fail("invalid initialization callback completion", context);
    if (ok && f.result)
        save(f.result, 8, context);
    pc = f.return_pc;
    if (arm) {
        reg[30] = pc;
        reg[31] = f.sp;
    } else
        reg[4] = f.sp + 8;
    reg[0] = ok;
}
static u64 once_api(unsigned id, const u64 *a) {
    u64 p = a[0];
    local_object(p, 8);
    if (id == ApiInitOnceInitialize) {
        for (unsigned i = 0; i < thread_count; i++)
            if (once_waits[i].address == p)
                fail("initialization has waiters", p);
        save(p, 8, 0);
        return 0;
    }
    if (id == ApiInitOnceComplete)
        return complete_once(p, a[1], a[2]);
    int execute = id == ApiInitOnceExecuteOnce;
    u32 flags = execute ? 0 : a[1];
    if (flags > 2 || (!execute && !a[2]))
        return error(87);
    if (!execute)
        access_at(a[2], 4, W);
    if (a[3])
        access_at(a[3], 8, W);
    u64 state = load(p, 8);
    if ((state & 3) == OnceDone) {
        if (!execute)
            save(a[2], 4, 0);
        if (a[3])
            save(a[3], 8, state & ~3ul);
        return 1;
    }
    if (flags == 1)
        return error(31);
    if (state && ((flags == 2) != (state == OnceAsync)))
        return error(87);
    if (state && flags != 2) {
        if ((state & 3) != OnceBusy || (state >> 2) == running + 1 || nesting || in_callback)
            fail("recursive or invalid synchronous initialization", p);
        once_waits[running] = (AddressWait){p, ++last_ticket};
        return block_until(LOCAL_WAIT, 0, 0xffffffffu);
    }
    save(p, 8, flags == 2 ? OnceAsync : 4 * (running + 1) + OnceBusy);
    if (!execute)
        save(a[2], 4, 1);
    else
        start_once_callback(a);
    return 1;
}
