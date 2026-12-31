// Each PE has a single interpreter worker, so virtual threads cannot
// consume CPU concurrently. Sample that worker's cumulative counters
// on a change of owner. A wait in the broker does not run the worker.
typedef struct {
    u64 created, exited, kernel, user;
} ThreadTimes;
static ThreadTimes thread_times[ThreadLimit];
static u64 previous_kernel, previous_user;
static int incomplete_times;
static int (*read_worker_times)(ThreadTimes *out);
static int worker_times(ThreadTimes *out) {
    Message m = {.op = ProcessInfo, .a = QueryProcessTimes, .value = ~0ul};
    u32 saved = last_error;
    int ok = !!rpc(&m);
    last_error = saved;
    if (!ok)
        return 0;
    if (m.n != 32)
        fail("worker time response", m.n);
    out->created = decode(m.data, 8);
    out->exited = decode(m.data + 8, 8);
    out->kernel = decode(m.data + 16, 8);
    out->user = decode(m.data + 24, 8);
    return out->created && !out->exited;
}
static void charge_thread_time(void) {
    if (incomplete_times)
        return;
    ThreadTimes now;
    if (!thread_time_requested || !read_worker_times || !read_worker_times(&now)) {
        // A late dynamic lookup cannot reconstruct already missed switches.
        incomplete_times = 1;
        return;
    }
    if (!thread_times[0].created)
        thread_times[0].created = now.created;
    else if (thread_times[0].created != now.created) {
        incomplete_times = 1;
        return;
    }
    // The two process CPU counters can be sampled at slightly different
    // instants. Never charge a negative delta or count it twice.
    ThreadTimes *t = thread_times + running;
    if (now.kernel > previous_kernel) {
        t->kernel += now.kernel - previous_kernel;
        previous_kernel = now.kernel;
    }
    if (now.user > previous_user) {
        t->user += now.user - previous_user;
        previous_user = now.user;
    }
}
static void mark_thread_time(unsigned index, int exited) {
    if (!thread_time_requested || !read_worker_times || !read_guest_time || incomplete_times)
        return;
    u32 saved = last_error;
    u64 now = read_guest_time(0);
    last_error = saved;
    if (exited)
        thread_times[index].exited = now;
    else
        thread_times[index].created = now;
}
static u64 get_thread_times(unsigned index, const u64 *args) {
    for (unsigned i = 1; i < 5; ++i) {
        if (!args[i])
            return error(87);
        access_at(args[i], 8, W);
    }
    thread_time_requested = 1;
    charge_thread_time();
    ThreadTimes t = thread_times[index];
    if (incomplete_times || !t.created || (threads[index].state == Terminated && !t.exited))
        return error(50);
    save(args[1], 8, t.created);
    save(args[2], 8, t.exited);
    save(args[3], 8, t.kernel);
    save(args[4], 8, t.user);
    return 1;
}
