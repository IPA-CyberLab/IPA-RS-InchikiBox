// Snapshot of this broker's guest process table. Slots are never
// recycled and their guest image names remain immutable until shutdown.
// A cursor is private to a tagged handle. No host task IDs cross IPC.
_Static_assert(ThreadLimit <= 8 && Clients * ThreadLimit < 256, "snapshot cursor capacity");
static int listed_process(unsigned slot) {
    if (slot >= clients || !channels[slot].pid || job_worker(slot) ||
        (program_worker(slot) && program_phase != ProgramRunning))
        return 0;
    if (slot && child_mode)
        return launched[slot].created && !launched[slot].process.done;
    if (group_channel(slot) && (device_mode || (service_mode && !*group_released(slot))))
        return 0;
    return 1;
}
// Each broker has its own private session namespace. No Linux session or
// credential is exposed. Service hosts and driver workers have no desktop.
static unsigned session_for_slot(unsigned slot) {
    if (job_worker(slot) || ((device_mode || service_mode) && group_channel(slot)))
        return 0;
    return InteractiveSessionId;
}
static u32 task_request(unsigned owner, Message *m) {
    unsigned n = m->n;
    u64 number = m->value;
    m->n = m->value = 0;
    if (n || m->c)
        return 87;
    if (m->op == QueryPidSession) {
        if (number || m->b)
            return 87;
        // Listing a task does not give PROCESS_QUERY_INFORMATION access.
        unsigned slot;
        u32 status = query_process(owner, m->a, &slot);
        if (status)
            return status;
        m->b = session_for_slot(slot);
        m->value = 1;
        return 0;
    }
    if (m->op == PublishThread) {
        Channel *c = channels + owner;
        if (number || m->b || m->a != c->thread_total || m->a >= ThreadLimit)
            return 87;
        c->thread_mask |= 1u << m->a;
        c->thread_total++;
        m->value = 1;
        return 0;
    }
    if (m->op == CaptureTasks) {
        if (number || m->b || !m->a)
            return 87;
        if (m->a & ~(ListProcesses | ListThreads))
            return 50;
        unsigned index = free_slot(owner, OpenCount);
        if (index == OpenCount)
            return 4;
        TaskCursor tasks = {.kinds = m->a};
        for (unsigned i = 0; i < clients; i++)
            if (listed_process(i))
                tasks.masks[i] = channels[i].thread_mask;
        handles[owner][index] = (Handle){.tasks = tasks};
        m->value = issue_handle(owner, index);
        return 0;
    }
    if (m->op != ReadTasks || (m->a != ListProcesses && m->a != ListThreads) || m->b > 1)
        return 87;
    Handle *handle = lookup(owner, number);
    if (!handle || !handle->tasks.kinds)
        return 6;
    TaskCursor *tasks = &handle->tasks;
    if (!(tasks->kinds & m->a))
        return 18;
    int process = m->a == ListProcesses;
    u8 *position = process ? &tasks->process : &tasks->thread;
    if (m->b)
        *position = 0;
    while (*position < (process ? Clients : Clients * ThreadLimit)) {
        unsigned entry = (*position)++, slot = process ? entry : entry / ThreadLimit;
        unsigned mask = tasks->masks[slot];
        if (!mask)
            continue;
        u32 pid = guest_pid(slot);
        if (process) {
            const GuestImage *image = image_paths + slot;
            if (image->name >= image->length || image->length >= ImageUnits)
                return 13;
            m->a = pid;
            m->b = child_mode && slot ? guest_pid(0) : 0;
            m->c = 0;
            for (; mask; mask >>= 1)
                m->c += mask & 1;
            m->n = 2 * (image->length - image->name);
            memcpy(m->data, image->path + image->name, m->n);
        } else {
            unsigned index = entry % ThreadLimit;
            if (!(mask & (1u << index)))
                continue;
            m->a = guest_tid(pid, index);
            m->b = pid;
        }
        m->value = 1;
        return 0;
    }
    return 18;
}
