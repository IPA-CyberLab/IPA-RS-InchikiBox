// Operate on the worker's immutable session, never the guest-writable
// PEB. Returning a private buffer gives A and W independent lifetimes.
static const u16 *terminal_label(unsigned *units) {
    static const u16 remote[] = u"IB-Remote#1", local[] = u"Console";
    *units = (seat_events ? sizeof remote : sizeof local) / 2;
    return seat_events ? remote : local;
}
static void terminal_text(u64 address, unsigned stride, const u16 *text, unsigned units) {
    // All labels are synthetic and in the ASCII subset of CP932.
    u8 *out = access_at(address, units * stride, W);
    for (unsigned i = 0; i < units; ++i)
        encode(out + i * stride, stride, text[i]);
}
static int terminal_state(u32 *state) {
    if (!process_session)
        return error(50);
    Message m = {.op = QueryConnection};
    if (!rpc(&m))
        return 0;
    *state = m.a;
    return 1;
}
static int terminal_list(const u64 *a, unsigned stride) {
    if (a[0])
        return error(50);
    if ((u32)a[1] || (u32)a[2] != 1 || !a[3] || !a[4])
        return error(87);
    u32 state;
    if (!terminal_state(&state))
        return 0;
    access_at(a[3], 8, W);
    access_at(a[4], 4, W);
    // Only this caller's visible interactive session. WTS_SESSION_INFO
    // uses 64-bit guest pointers and padding after the ID and state.
    unsigned units;
    const u16 *name = terminal_label(&units);
    Block *block = allocate(24 + units * stride, SessionAllocation);
    if (!block)
        return error(8);
    u64 base = block->handle;
    save(base, 4, process_session);
    save(base + 8, 8, base + 24);
    save(base + 16, 4, state);
    terminal_text(base + 24, stride, name, units);
    save(a[3], 8, base);
    save(a[4], 4, 1);
    return 1;
}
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
    case 5: // WTSUserName
        text = process_session ? GUEST_LOGIN : u"";
        bytes = stride * (process_session ? sizeof GUEST_LOGIN / 2 : 1);
        break;
    case 6: { // WTSWinStationName
        if (!process_session)
            return error(50);
        unsigned units;
        text = terminal_label(&units);
        bytes = units * stride;
        break;
    }
    case 7: // WTSDomainName
        station_name(station);
        text = process_session ? station : u"";
        bytes = stride * (process_session ? StationLength + 1 : 1);
        break;
    case 8: // WTSConnectState
        if (!terminal_state(&scalar))
            return 0;
        bytes = 4;
        break;
    case 16: // WTSClientProtocolType. A relay does not identify the transport.
        if (!process_session || seat_events)
            return error(50);
        scalar = 0; // Local console.
        bytes = 2;
        break;
    case 29: // WTSIsRemoteSession
        if (!process_session)
            return error(50);
        scalar = !!seat_events;
        bytes = 1; // WTSIsRemoteSession returns a single BOOLEAN, even for W.
        break;
    default:
        return error(50);
    }
    access_at(a[3], 8, W);
    access_at(a[4], 4, W);
    Block *block = allocate(bytes, SessionAllocation);
    if (!block)
        return error(8);
    if (text)
        terminal_text(block->handle, stride, text, bytes / stride);
    else
        save(block->handle, bytes, scalar);
    save(a[3], 8, block->handle);
    save(a[4], 4, bytes);
    return 1;
}
static u32 terminal_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiWTSGetActiveConsoleSessionId:
        return seat_events ? 0xffffffffu : InteractiveSessionId;
    case ApiWTSEnumerateSessionsW:
    case ApiWTSEnumerateSessionsA:
        return terminal_list(a, id == ApiWTSEnumerateSessionsW ? 2 : 1);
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
