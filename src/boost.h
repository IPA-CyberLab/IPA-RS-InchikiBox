// Windows changes the dynamic priority on I/O completion. The guest
// scheduler implements a single preferred turn followed by a normal turn.
// The host policy and the per-session CPU budget are never changed.
static int priority_cooldown;
static void completed_io(GuestThread *t) {
    if (!disable_process_boost && !t->disable_boost)
        t->io_ready = 1;
}
static unsigned next_runnable(void) {
    unsigned ordinary = ThreadLimit, preferred = ThreadLimit;
    for (unsigned i = 1; i <= thread_count; i++) {
        unsigned k = (running + i) % thread_count;
        GuestThread *t = threads + k;
        if (t->state != Runnable || t->suspensions)
            continue;
        if (ordinary == ThreadLimit)
            ordinary = k;
        if (!priority_cooldown && !disable_process_boost && !t->disable_boost && t->io_ready &&
            k != running) {
            preferred = k;
            break;
        }
    }
    priority_cooldown = preferred != ThreadLimit;
    unsigned selected = priority_cooldown ? preferred : ordinary;
    if (selected != ThreadLimit)
        threads[selected].io_ready = 0;
    return selected;
}
