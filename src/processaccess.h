enum { TokenQuery = 8, TokenAdjust = 32, TokenReadControl = 0x20000 };
// Controlled handles are restricted to the caller and the children it
// started. Linux process identifiers and descriptors never enter this API.
enum { RightTerminate = 1, RightSet = 0x200, RightQuery = 0x400, RightLimited = 0x1000 };
static u32 query_process(unsigned owner, u32 pid, unsigned *target) {
    if (!pid || pid % 4 || pid / 4 > clients)
        return 87;
    unsigned slot = pid / 4 - 1;
    if (slot != owner && (!child_mode || owner || !launched[slot].created))
        return 5;
    if (!channels[slot].pid || launched[slot].process.done)
        return 87;
    *target = slot;
    return 0;
}
static u32 process_acquire(unsigned owner, Message *m, u64 inherit) {
    u32 rights = m->b;
    unsigned slot;
    u32 status = query_process(owner, m->c, &slot);
    if (status)
        return status;
    if (inherit)
        return 50;
    if (!rights || (rights & ~(RightQuery | RightLimited | RightTerminate | RightSet | CanWait)) ||
        ((rights & (RightTerminate | RightSet)) && slot != owner))
        return 5;
    unsigned index = free_slot(owner, OpenCount);
    if (index == OpenCount)
        return 4;
    handles[owner][index] = (Handle){
        .completion = &launched[slot].process, .granted = rights, .rights = rights & CanWait};
    m->value = issue_handle(owner, index);
    return 0;
}
// Obtain a 100 ns count for the already isolated PE, including the
// interpreter. Clock IDs are constructed only from a live broker child.
// A stopped child has a final pair of values recorded by wait4.
static int task_clock(const Channel *c, int user, u64 *ticks) {
    if (c->pid <= 0 || c->pid > 0x0fffffff)
        return 0;
    long id = -8 * (c->pid + 1) + user;
    long ts[2] = {0};
    if (call(Clock, id, ts, 0) || ts[0] < 0 || (u64)ts[1] >= 1000000000ul)
        return 0;
    *ticks = (u64)ts[0] * 10000000ul + (u64)ts[1] / 100;
    return 1;
}
static u32 task_times(Message *m, unsigned slot) {
    const Channel *c = channels + slot;
    u64 user = c->user_time, kernel = c->kernel_time;
    if (!c->created_at)
        return 50;
    if (c->pid) {
        u64 total;
        if (!task_clock(c, 1, &user) || !task_clock(c, 0, &total) || total < user)
            return 50;
        kernel = total - user;
    } else if (!c->finished_at)
        return 50;
    encode(m->data, 8, c->created_at);
    encode(m->data + 8, 8, c->finished_at);
    encode(m->data + 16, 8, kernel);
    encode(m->data + 24, 8, user);
    m->n = 32;
    return 0;
}
static u32 process_details(unsigned owner, Message *m, u64 handle) {
    if (owner >= clients)
        return 87;
    if (m->a == AcquireProcess)
        return process_acquire(owner, m, handle);
    if (m->a == CheckPrimaryToken) {
        Handle *token = lookup(owner, handle);
        if (!token || token->security != HandleToken)
            return 6;
        if (!m->b || (m->b & ~(TokenQuery | TokenAdjust)) || m->c)
            return 87;
        if (m->b & ~token->granted)
            return 5;
        m->value = 1;
        return 0;
    }
    if (m->a == ChangeFaultFlags && handle != ~0ul)
        return 5;
    unsigned slot = owner;
    if (handle != ~0ul) {
        Handle *h = lookup(owner, handle);
        if (!h || !h->completion)
            return 6;
        for (slot = 0; slot < clients; slot++)
            if (h->completion == &launched[slot].process &&
                (slot == owner || (child_mode && !owner && launched[slot].created)))
                break;
        if (slot == clients)
            return 6;
        if (m->a == AuthorizeSelfExit) {
            if (slot != owner || !(h->granted & RightTerminate))
                return 5;
        } else if (m->a == ChangeProcessBoost) {
            if (slot != owner || !(h->granted & RightSet))
                return 5;
        } else if (m->a == QueryFaultFlags && h->granted && !(h->granted & RightQuery)) {
            return 5;
        } else if (h->granted && !(h->granted & (RightQuery | RightLimited)))
            return 5;
    }
    if (m->a >= ChangeProcessBoost && m->a <= QueryFaultFlags &&
        (m->c || ((m->a == QueryProcessBoost || m->a == QueryFaultFlags) && m->b)))
        return 87;
    Child *target = launched + slot;
    m->c = 0;
    switch (m->a) {
    case QueryProcessId:
        m->b = guest_pid(slot);
        m->c = target->process.done;
        break;
    case QueryProcessExit:
        m->b = target->process.done ? target->process.status : 259;
        break;
    case QueryProcessHandles:
        if (slot == owner) {
            m->b = broker_handle_count(owner);
            m->c = 1; // Include worker-private streams, searches and threads.
        } else if (target->process.done)
            m->b = 0;
        else if (target->started)
            return 50;
        else
            m->b = broker_handle_count(slot) + (target->standard[0] ? 0 : 3);
        break;
    case ChangeProcessBoost:
        if (m->b > 1)
            return 87;
        if (slot != owner || target->process.done)
            return 5;
        target->disable_boost = m->b;
        break;
    case QueryProcessBoost:
        if (target->process.done)
            return 5;
        m->b = target->disable_boost;
        break;
    case ChangeFaultFlags:
        if (m->b & ~0x7ffu)
            return 87;
        if (m->b & ~(1u | 4u | 32u))
            return 50;
        if (target->process.done)
            return 5;
        target->fault_flags = m->b;
        break;
    case QueryFaultFlags:
        if (target->process.done)
            return 5;
        m->b = target->fault_flags;
        break;
    case QueryProcessPriority:
        if (target->process.done)
            return 5;
        m->b = 0x20; // NORMAL_PRIORITY_CLASS, the implemented class
        break;
    case QueryProcessTimes: {
        u32 status = task_times(m, slot);
        if (status)
            return status;
        break;
    }
    case OpenPrimaryToken: {
        if (slot != owner)
            return 5;
        if (service_mode && (owner || boot_service))
            return 50;
        if (!m->b || (m->b & ~(TokenQuery | TokenAdjust | TokenReadControl)))
            return 5;
        unsigned index = free_slot(owner, OpenCount);
        if (index == OpenCount)
            return 4;
        handles[owner][index] = (Handle){.security = HandleToken, .granted = m->b};
        m->value = issue_handle(owner, index);
        return 0;
    }
    case AuthorizeSelfExit:
        if (slot != owner)
            return 5;
        break;
    default:
        return 87;
    }
    m->value = 1;
    return 0;
}
