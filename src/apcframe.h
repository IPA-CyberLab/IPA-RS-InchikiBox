// Dispatch from the main instruction loop, after the wait has saved
// its ordinary return PC and result. An APC can itself block, run a
// nested alertable wait or exit the thread. There is no host recursion.
typedef struct {
    GuestThread interrupted;
    u64 return_sp;
    unsigned nesting;
} ApcFrame;
static ApcFrame apc_frames[ThreadLimit][ApcDepth];
static void start_apc(void) {
    ApcQueue *q = &apcs[running];
    if (!q->count || q->depth >= ApcDepth || in_callback || threads[running].state != Runnable)
        fail("APC dispatch state or depth", q->depth);
    while (q->timer[q->head] && !dispatch_timer_apc(q->timer[q->head])) {
        q->head = (q->head + 1) % ApcLimit;
        if (!--q->count) {
            q->deliver = 0;
            return;
        }
    }
    UserApc item = q->pending[q->head];
    access_at(item.target, arm ? 4 : 1, X);
    u64 sp = reg[arm ? 31 : 4], base = STACK_AT(running);
    if (sp < base + 96 || sp > base + stack_bytes(running))
        fail("APC stack", sp);
    sp = (sp - 32) & ~15ul;
    ApcFrame *frame = &apc_frames[running][q->depth++];
    switch_out(&frame->interrupted);
    frame->interrupted.started = 1;
    frame->nesting = nesting;
    q->head = (q->head + 1) % ApcLimit;
    q->count--;
    q->deliver = 0;
    exclusive_bytes = 0;
    if (arm) {
        reg[0] = item.parameter;
        reg[1] = item.second;
        reg[2] = item.third;
        reg[30] = APC_RETURN;
        reg[31] = sp;
        frame->return_sp = sp;
    } else {
        reg[1] = item.parameter;
        reg[2] = item.second;
        reg[8] = item.third;
        reg[4] = sp - 40;
        save(reg[4], 8, APC_RETURN);
        frame->return_sp = sp - 32;
    }
    pc = item.target;
}
static void finish_apc(void) {
    ApcQueue *q = &apcs[running];
    if (!q->depth)
        fail("no APC frame", pc);
    ApcFrame *frame = &apc_frames[running][q->depth - 1];
    if (reg[arm ? 31 : 4] != frame->return_sp || nesting != frame->nesting || in_callback)
        fail("APC return stack", reg[arm ? 31 : 4]);
    q->depth--;
    switch_in(&frame->interrupted);
    exclusive_bytes = 0;
    if (q->count)
        start_apc();
}
