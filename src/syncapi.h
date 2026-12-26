// Use the process ANSI code page for A entry points. Local\\ is a
// session selector, never a host path. No host-global namespace exists.
static int sync_name(Message *m, u64 address, int wide) {
    if (!address)
        return 1;
    if (!guest_text(&address, wide, m->data, 2 * (NameUnits + 6), &m->n))
        return 0;
    if (!m->n)
        return error(123);
    unsigned separator = 0;
    for (unsigned i = 0; i < m->n; i += 2)
        if (decode(m->data + i, 2) == '\\') {
            separator = i + 2;
            break;
        }
    if (separator) {
        static const u16 prefix[] = u"Local\\";
        if (separator != sizeof prefix - 2)
            return error(123);
        for (unsigned i = 0; i < separator / 2; i++)
            if (decode(m->data + i * 2, 2) != prefix[i])
                return error(123);
        m->n -= separator;
        if (!m->n)
            return error(123);
        memmove(m->data, m->data + separator, m->n);
    }
    if (m->n >= 2 * NameUnits)
        return error(206);
    return 1;
}
static u64 sync_api(unsigned id, const u64 *a) {
    int wide = 0;
    switch (id) {
#define PAIR(api)                                                                                  \
    case Api##api##A:                                                                              \
        id = Api##api##W;                                                                          \
        break
        PAIR(CreateEvent);
        PAIR(CreateMutex);
        PAIR(CreateSemaphore);
        PAIR(OpenEvent);
        PAIR(OpenMutex);
        PAIR(OpenSemaphore);
        PAIR(CreateEventEx);
        PAIR(CreateMutexEx);
        PAIR(CreateSemaphoreEx);
#undef PAIR
    default:
        wide = 1;
        break;
    }
    Message m = {.c = running};
    int event = id == ApiCreateEventW || id == ApiCreateEventExW;
    int mutex = id == ApiCreateMutexW || id == ApiCreateMutexExW;
    int semaphore = id == ApiCreateSemaphoreW || id == ApiCreateSemaphoreExW;
    if (event || mutex || semaphore) {
        if (!default_security(a[0], &m.inherit))
            return 0;
        int extended =
            id == ApiCreateEventExW || id == ApiCreateMutexExW || id == ApiCreateSemaphoreExW;
        u32 flags = extended ? (u32)a[semaphore ? 4 : 2] : 0;
        if (flags & ~(event ? 3u : mutex ? 1u : 0u))
            return error(87);
        if (extended)
            m.value = SyncAccess | (u32)a[semaphore ? 5 : 3];
        m.op = event ? OpenEvent : mutex ? OpenMutex : OpenSemaphore;
        // Extended events and mutexes pass the name first and pack the
        // initial state into flags. Semaphore counts retain their positions.
        u64 name;
        if (extended && !semaphore) {
            name = a[1];
            m.a = flags & 1;
            m.b = !!(flags & 2);
        } else {
            name = a[mutex ? 2 : 3];
            m.a = a[1];
            if (!mutex)
                m.b = a[2];
        }
        if (!sync_name(&m, name, wide))
            return 0;
        return rpc(&m);
    }
    if (id == ApiOpenEventW || id == ApiOpenMutexW || id == ApiOpenSemaphoreW) {
        m.inherit = !!(u32)a[1];
        if (!a[2])
            return error(87);
        m.op = id == ApiOpenEventW ? FindEvent : id == ApiOpenMutexW ? FindMutex : FindSemaphore;
        m.a = a[0];
        if (!sync_name(&m, a[2], wide))
            return 0;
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
