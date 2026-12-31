// Operate on the worker's immutable session, never the guest-writable
// PEB. Returning a private buffer gives A and W independent lifetimes.
static int terminal_query(const u64 *a, unsigned stride) {
    if (a[0])
        return error(50); // Only WTS_CURRENT_SERVER_HANDLE.
    if ((u32)a[1] != 0xffffffff && (u32)a[1] != process_session)
        return error(7022); // ERROR_CTX_WINSTATION_NOT_FOUND
    if (!a[3] || !a[4])
        return error(87);
    u16 station[StationLength + 1];
    const u16 *text = 0;
    unsigned bytes;
    u32 scalar = process_session;
    switch ((u32)a[2]) {
    case 4: // WTSSessionId
        bytes = 4;
        break;
    case 8: { // WTSConnectState
        if (!process_session)
            return error(50);
        Message m = {.op = QueryConnection};
        if (!rpc(&m))
            return 0;
        scalar = m.a;
        bytes = 4;
        break;
    }
    case 5: // WTSUserName
        text = process_session ? GUEST_LOGIN : u"";
        bytes = stride * (process_session ? sizeof GUEST_LOGIN / 2 : 1);
        break;
    case 7: // WTSDomainName
        station_name(station);
        text = process_session ? station : u"";
        bytes = stride * (process_session ? StationLength + 1 : 1);
        break;
    default:
        return error(50);
    }
    access_at(a[3], 8, W);
    access_at(a[4], 4, W);
    Block *block = allocate(bytes, SessionAllocation);
    if (!block)
        return error(8);
    if (text) {
        // Both synthetic names are ASCII, including under CP932.
        u8 *out = access_at(block->handle, bytes, W);
        for (unsigned i = 0; i < bytes / stride; ++i)
            encode(out + i * stride, stride, text[i]);
    } else
        save(block->handle, 4, scalar);
    save(a[3], 8, block->handle);
    save(a[4], 4, bytes);
    return 1;
}
static int terminal_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiProcessIdToSessionId: {
        if (!a[1])
            return error(87);
        u32 session = process_session;
        if ((u32)a[0] != process_id) {
            Message m = {.op = QueryPidSession, .a = a[0]};
            if (!rpc(&m))
                return 0;
            session = m.b;
        }
        save(a[1], 4, session);
        return 1;
    }
    case ApiWTSQuerySessionInformationW:
    case ApiWTSQuerySessionInformationA:
        return terminal_query(a, id == ApiWTSQuerySessionInformationW ? 2 : 1);
    case ApiWTSRegisterSessionNotification:
    case ApiWTSUnRegisterSessionNotification: {
        if (!process_session)
            return error(50);
        int add = id == ApiWTSRegisterSessionNotification;
        Message m = {.op = WatchSession, .value = a[0], .a = add, .b = add ? (u32)a[1] : 0};
        return !!rpc(&m);
    }
    case ApiWTSFreeMemory: {
        if (a[0]) {
            Block *b = by_handle(a[0]);
            if (!b || b->kind != SessionAllocation)
                return error(6);
            discard(b);
        }
        return 0; // VOID
    }
    default:
        return error(50);
    }
}
