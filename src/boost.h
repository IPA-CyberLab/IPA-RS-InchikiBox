// Windows changes the dynamic priority on I/O completion. The guest
// scheduler implements a single preferred turn followed by a normal turn.
// The host policy and the per-session CPU budget are never changed.
static int priority_cooldown;
static void completed_io(GuestThread *t) {
    if (!disable_process_boost && !t->disable_boost)
        t->io_ready = 1;
}
// A single guest processor, NORMAL_PRIORITY_CLASS. Rank runnable threads
// by base priority and keep the round-robin order at equal priority.
// An explicit yield gives another ready thread a turn even at a lower
// priority. A quantum boundary alone does not do so.
static unsigned next_runnable(void) {
    unsigned ordinary = ThreadLimit, preferred = ThreadLimit;
    int best = -16;
    for (unsigned i = 1; i <= thread_count; i++) {
        unsigned k = (running + i) % thread_count;
        GuestThread *t = threads + k;
        if (t->state != Runnable || t->suspensions || t->priority < best)
            continue;
        if (k == running && t->report_yield && ordinary != ThreadLimit)
            continue;
        if (t->priority > best) {
            ordinary = k;
            best = t->priority;
            preferred = ThreadLimit;
        }
        if (!priority_cooldown && !disable_process_boost && !t->disable_boost && t->io_ready &&
            k != running && preferred == ThreadLimit)
            preferred = k;
    }
    priority_cooldown = preferred != ThreadLimit;
    unsigned selected = priority_cooldown ? preferred : ordinary;
    if (selected != ThreadLimit)
        threads[selected].io_ready = 0;
    return selected;
}
