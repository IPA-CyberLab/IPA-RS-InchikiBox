static u64 waitable_api(unsigned id, const u64 *a) {
    Message m = {0};
    if (id == ApiCancelWaitableTimer || id == ApiSetWaitableTimer || id == ApiSetWaitableTimerEx) {
        m.value = a[0];
        m.op = id == ApiCancelWaitableTimer ? StopTimer : ArmTimer;
        u64 callback = 0, argument = 0;
        if (m.op == ArmTimer) {
            if (!a[1] || (u32)a[2] > 0x7fffffffu)
                return error(87);
            if (id == ApiSetWaitableTimerEx && (a[5] || (u32)a[6]))
                return error(50);
            u64 due = load(a[1], 8);
            m.a = (u32)a[2];
            m.b = (u32)due;
            m.c = due >> 32;
            m.inherit = id == ApiSetWaitableTimer && (u32)a[5];
            callback = a[3];
            argument = a[4];
            if (callback) {
                // Only accept executable PE code in this worker. Check
                // the permission again on dispatch, after any unmaps.
                if (!image_fetch(callback, arm ? 4 : 1))
                    return error(50);
                if (arm && (callback & 3))
                    return error(87);
                if (apc_full(&apcs[running]))
                    m.inherit |= TimerReplaceOnly;
                m.inherit |= (running + 1) << 1;
            }
        }
        u64 ok = rpc(&m);
        if (ok && (callback || m.a))
            link_timer_apc(m.a, callback, argument);
        return ok;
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
