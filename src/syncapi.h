static u64 sync_api(unsigned id, const u64 *a) {
    Message m = {.c = running};
    if (id == ApiCreateEventW || id == ApiCreateMutexW || id == ApiCreateSemaphoreW) {
        if (a[0])
            fail("unsupported synchronization security attributes", a[0]);
        m.op = id == ApiCreateEventW   ? OpenEvent
               : id == ApiCreateMutexW ? OpenMutex
                                       : OpenSemaphore;
        m.a = a[1];
        if (m.op != OpenMutex)
            m.b = a[2];
        u64 name = m.op == OpenMutex ? a[2] : a[3];
        if (name)
            name_argument(&m, name);
        return rpc(&m);
    }
    if (id == ApiOpenEventW || id == ApiOpenMutexW || id == ApiOpenSemaphoreW) {
        if ((u32)a[1])
            fail("inheritable synchronization handle", a[1]);
        if (!a[2])
            return error(87);
        m.op = id == ApiOpenEventW ? FindEvent : id == ApiOpenMutexW ? FindMutex : FindSemaphore;
        m.a = a[0];
        name_argument(&m, a[2]);
        return rpc(&m);
    }
    m.value = a[0];
    if (id == ApiSetEvent)
        m.op = Signal;
    else if (id == ApiResetEvent)
        m.op = Reset;
    else if (id == ApiReleaseMutex)
        m.op = UnlockMutex;
    else if (id == ApiReleaseSemaphore) {
        m.op = PostSemaphore;
        m.a = a[1];
        if (a[2])
            access_at(a[2], 4, W);
    } else
        fail("synchronization API", id);
    u64 result = rpc(&m);
    if (result && m.op == PostSemaphore && a[2])
        save(a[2], 4, m.b);
    if (result && m.op != Reset && thread_count > 1)
        yield_thread = 1;
    return result;
}
