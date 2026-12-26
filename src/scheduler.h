static GuestThread *thread_object(u64 handle) {
    if (handle <= ThreadHandle || (handle - ThreadHandle) % 4 ||
        (handle - ThreadHandle) / 4 >= thread_count)
        return 0;
    GuestThread *t = &threads[(handle - ThreadHandle) / 4];
    return t->open ? t : 0;
}
static int thread_handle_range(u64 h) {
    return h >= ThreadHandle && h < ThreadHandle + 4 * ThreadLimit;
}
static u64 close_thread(u64 h) {
    GuestThread *t = thread_object(h);
    if (!t)
        return error(6);
    t->open = 0;
    return 1;
}
static u64 create_thread(const u64 *a) {
    if (a[0] || a[1] > StackSize || ((u32)a[4] & ~4u))
        return error(50);
    if (thread_count == ThreadLimit)
        return error(8);
    if (arm && a[2] % 4)
        return error(87);
    access_at(a[2], arm ? 4 : 1, X);
    if (a[5])
        access_at(a[5], 4, W);
    unsigned index = thread_count++;
    thread_memory |= 1u << index;
    GuestThread *t = &threads[index];
    t->state = (u32)a[4] ? Suspended : Runnable;
    t->open = 1;
    t->start = a[2];
    t->parameter = a[3];
    identity(index);
    if (a[5])
        save(a[5], 4, thread_id(index));
    if (t->state == Runnable)
        yield_thread = 1;
    return ThreadHandle + 4 * index;
}
static u64 block_until(u64 event, unsigned join, u32 milliseconds) {
    if (in_callback)
        fail("blocking TLS callback", running);
    u64 end = ~0ul;
    if (milliseconds != 0xffffffffu) {
        Message now = {.op = Timestamp};
        end = rpc(&now) + milliseconds * 1000000ul;
    }
    GuestThread *t = &threads[running];
    t->state = Blocked;
    t->waiting_on = event;
    t->join = join;
    t->until = end;
    yield_thread = 1;
    // Replaced in the saved context before this thread executes again.
    return 0;
}
static u64 wait_object(u64 handle, u32 ms) {
    if (thread_handle_range(handle)) {
        GuestThread *t = thread_object(handle);
        if (!t) {
            last_error = 6;
            return 0xffffffffu;
        }
        if (t->state == Terminated)
            return 0;
        return ms ? block_until(0, t - threads, ms) : 258;
    }
    if (thread_count == 1 || !ms)
        return event_api(ApiWaitForSingleObject, handle, ms, 0, 0);
    u64 first = event_api(ApiWaitForSingleObject, handle, 0, 0, 0);
    return first == 258 ? block_until(handle, 0, ms) : first;
}
static u64 schedule_api(unsigned id, const u64 *a) {
    if (id == ApiCreateThread)
        return create_thread(a);
    if (id == ApiSleep) {
        if (!(u32)a[0]) {
            yield_thread = 1;
            return 0;
        }
        return block_until(0, 0, a[0]);
    }
    GuestThread *t = thread_object(a[0]);
    if (!t) {
        last_error = 6;
        return id == ApiResumeThread ? 0xffffffffu : 0;
    }
    if (id == ApiGetExitCodeThread) {
        if (!a[1])
            return error(87);
        save(a[1], 4, t->state == Terminated ? t->status : 259);
        return 1;
    }
    if (id == ApiGetThreadId)
        return thread_id(t - threads);
    if (id == ApiResumeThread) {
        if (t->state != Suspended)
            return 0;
        t->state = Runnable;
        yield_thread = 1;
        return 1;
    }
    fail("unsupported thread operation", id);
}
static void switch_out(GuestThread *t) {
    memcpy(t->regs, reg, sizeof reg);
    memcpy(t->simd, vectors, sizeof vectors);
    t->ip = pc;
    t->z = zero;
    t->c = carry;
    t->n = negative;
    t->v = overflow;
    t->p = parity;
}
static void switch_in(GuestThread *t) {
    memcpy(reg, t->regs, sizeof reg);
    memcpy(vectors, t->simd, sizeof vectors);
    pc = t->ip;
    zero = t->z;
    carry = t->c;
    negative = t->n;
    overflow = t->v;
    parity = t->p;
    last_error = load(TEB + 0x68, 4);
    if (!t->started) {
        t->started = 1;
        notify_threads(2);
    }
}
static void resume_wait(GuestThread *t, u32 result) {
    t->state = Runnable;
    // A message wait retries the API gate with its original arguments.
    if (t->waiting_on != QUEUE_WAIT && t->waiting_on != WINDOW_WAIT)
        t->regs[0] = result;
    if (result == 0xffffffffu)
        save(TEB_AT(t - threads) + 0x68, 4, 6);
    t->join = t->waiting_on = t->until = 0;
}
static void schedule(void) {
    switch_out(&threads[running]);
    yield_thread = 0;
    quantum = Quantum;
    Message batch = {.op = WaitBatch};
    unsigned slot[ThreadLimit];
    unsigned count = 0;
    for (unsigned i = 0; i < thread_count; i++) {
        GuestThread *t = &threads[i];
        if (t->state == Blocked && t->join && threads[t->join].state == Terminated)
            resume_wait(t, 0);
        if (t->state == Blocked && (!t->join || t->until != ~0ul)) {
            slot[count++] = i;
            encode(batch.data + batch.n, 8, t->waiting_on);
            encode(batch.data + batch.n + 8, 8, t->until);
            batch.n += 16;
        }
        if (t->state == Runnable)
            batch.a = 1; // nonblocking poll when another thread can run
    }
    if (count) {
        u64 result = rpc(&batch);
        if (batch.a)
            service_command = batch.a;
        if (result >> count || ((batch.b | batch.c) & ~result) || (batch.b & batch.c))
            fail("invalid wait response", result);
        for (unsigned j = 0; j < count; j++) {
            unsigned bit = 1u << j;
            if (result & bit)
                resume_wait(&threads[slot[j]], batch.c & bit   ? 0xffffffffu
                                               : batch.b & bit ? 258
                                                               : 0);
        }
    }
    for (unsigned i = 1; i <= thread_count; i++) {
        unsigned next = (running + i) % thread_count;
        if (threads[next].state == Runnable) {
            if (next != running)
                exclusive_bytes = 0;
            running = next;
            switch_in(&threads[next]);
            return;
        }
    }
    fail("no runnable thread or pending wakeup", thread_count);
}
