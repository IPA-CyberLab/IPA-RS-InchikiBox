static u64 waitable_api(unsigned id, const u64 *a) {
    Message m = {0};
    if (id == ApiCancelWaitableTimer || id == ApiSetWaitableTimer || id == ApiSetWaitableTimerEx) {
        m.value = a[0];
        m.op = id == ApiCancelWaitableTimer ? StopTimer : ArmTimer;
        if (m.op == ArmTimer) {
            if (!a[1] || (u32)a[2] > 0x7fffffffu)
                return error(87);
            if (a[3] || a[4] || (id == ApiSetWaitableTimerEx && (a[5] || (u32)a[6])))
                return error(50);
            u64 due = load(a[1], 8);
            m.a = (u32)a[2];
            m.b = (u32)due;
            m.c = due >> 32;
            m.inherit = id == ApiSetWaitableTimer && (u32)a[5];
        }
        return rpc(&m);
    }
    int wide = id == ApiCreateWaitableTimerW || id == ApiCreateWaitableTimerExW ||
               id == ApiOpenWaitableTimerW;
    int extended = id == ApiCreateWaitableTimerExA || id == ApiCreateWaitableTimerExW;
    int existing = id == ApiOpenWaitableTimerA || id == ApiOpenWaitableTimerW;
    if (existing) {
        if (!a[2])
            return error(87);
        m.op = FindTimer;
        m.inherit = !!(u32)a[1];
        m.a = (u32)a[0];
    } else {
        if (!default_security(a[0], &m.inherit))
            return 0;
        m.op = OpenTimer;
        m.a = extended ? (u32)a[2] : !!(u32)a[1];
        if (extended)
            m.value = SyncAccess | (u32)a[3];
    }
    if (!object_argument(&m, a[extended ? 1 : 2], wide))
        return 0;
    return rpc(&m);
}
