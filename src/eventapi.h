// A and W readers can alternate on one open. Each cursor is private to
// a worker. The broker authenticates the handle on every record request.
typedef struct {
    u64 handle;
    u32 last;
} LogCursor;
static LogCursor log_cursors[OpenCount];

static u64 log_report(const u64 *a, int wide) {
    unsigned count = (u16)a[5], raw = (u32)a[6];
    if (count > LogInsertions || raw > FileBytes || (count && !a[7]) || (raw && !a[8]))
        return error(87);
    Message m = {.op = LogReport,
                 .value = a[0],
                 .a = a[3],
                 .b = (u16)a[1] | (u32)a[2] << 16,
                 .c = count,
                 .view = raw};
    if (a[4]) {
        GuestSid sid;
        if (!sid_fetch(a[4], &sid))
            return error(SidInvalid);
        m.n = sid_size(&sid);
        memcpy(m.data, sid.data, m.n);
        m.c |= m.n << 16;
    }
    for (unsigned i = 0; i < count; i++) {
        u64 text = load(a[7] + 8 * i, 8);
        if (FileBytes - m.n < 2)
            return error(87);
        unsigned n;
        if (!guest_text(&text, wide, m.data + m.n, FileBytes - m.n - 2, &n))
            return 0;
        m.n += n + 2; // zero-initialized terminator
    }
    if (raw > FileBytes - m.n)
        return error(87);
    if (raw)
        memcpy(m.data + m.n, access_at(a[8], raw, R), raw);
    m.n += raw;
    return rpc(&m);
}
// Read both labels through their terminators. Padding must not turn
// into extra characters when rebuilding the CP932 form of the record.
static unsigned log_format(Message *m, int wide) {
    u8 *p = m->data;
    unsigned n = m->n;
    if (n < LogHeader + 8 || (n & 3) || decode(p, 4) != n || decode(p + n - 4, 4) != n ||
        decode(p + 4, 4) != LogSignature || decode(p + 8, 4) != m->a || !m->b || m->a < m->b ||
        m->a > m->c)
        fail("invalid event record", n);
    unsigned start = decode(p + 36, 4), raw = decode(p + 48, 4), data = decode(p + 52, 4);
    if (start < LogHeader + 4 || (start & 3) || start > data || data > n - 4 ||
        raw > n - 4 - data || n - 4 - data - raw > 3 ||
        !log_strings(p + start, data - start, decode(p + 26, 2)))
        fail("invalid event fields", n);
    unsigned sid = decode(p + 40, 4), sid_at = decode(p + 44, 4);
    if (sid > start - LogHeader - 4 || sid_at != (sid ? start - sid : 0) ||
        !log_sid(p + sid_at, sid))
        fail("invalid event SID", sid);
    unsigned name_end = start - sid, at = LogHeader;
    for (unsigned label = 0; label < 2; ++label) {
        unsigned begin = at;
        while (at < name_end && decode(p + at, 2))
            at += 2;
        if (at == begin || at == name_end)
            fail("invalid event label", label);
        at += 2;
    }
    if (((at + 3) & ~3u) != name_end)
        fail("event label padding", start);
    if (wide)
        return n;
    // One CP932 scalar takes at most two bytes. Both strings and their
    // padding therefore fit in the original record's allocation.
    u8 *out = nls_work.bytes;
    unsigned labels = ansi_bytes(p + LogHeader, at - LogHeader, out);
    unsigned prefix = (labels + 3) & ~3u;
    memset(out + labels, 0, prefix - labels);
    if (sid) {
        memcpy(out + prefix, p + sid_at, sid);
        encode(p + 44, 4, LogHeader + prefix);
        prefix += sid;
    }
    unsigned strings = ansi_bytes(p + start, data - start, out + prefix);
    unsigned used = prefix + strings + raw;
    memcpy(out + prefix + strings, p + data, raw);
    unsigned aligned = (used + 3) & ~3u;
    memset(out + used, 0, aligned - used);
    memcpy(p + LogHeader, out, aligned);
    n = LogHeader + aligned + 4;
    encode(p, 4, n);
    encode(p + 36, 4, LogHeader + prefix);
    encode(p + 52, 4, LogHeader + prefix + strings);
    encode(p + n - 4, 4, n);
    return n;
}
static u32 log_read(const u64 *a, int wide) {
    u32 flags = a[1], offset = a[2], capacity = a[4];
    if (!a[3] || !a[5] || !a[6] || capacity > 0x7ffff ||
        (flags != 5 && flags != 6 && flags != 9 && flags != 10))
        return error(87);
    access_at(a[5], 4, W);
    access_at(a[6], 4, W);
    unsigned i = number_index(a[0], LogBase, LogTags);
    if (i >= OpenCount || !a[0] || log_cursors[i].handle != a[0])
        return error(6);
    LogCursor *cursor = log_cursors + i;
    int back = !!(flags & 8), seek = !!(flags & 2);
    u32 serial = seek ? offset : 0;
    unsigned used = 0;
    if (!seek && cursor->last) {
        serial = back ? cursor->last - 1 : cursor->last + 1;
        if (!serial) {
            save(a[5], 4, 0);
            return error(38);
        }
    }
    // Bound this call by the first reply's range. New records can be
    // observed by a later call. A short buffer never advances the cursor.
    u32 end = 0, previous = last_error;
    for (unsigned j = 0; j < LogEntries; ++j) {
        Message m = {.op = LogRead, .value = a[0], .a = serial, .b = back, .c = seek};
        if (!rpc(&m)) {
            if (!used) {
                save(a[5], 4, 0);
                return 0;
            }
            last_error = previous;
            break;
        }
        if (!j)
            end = back ? m.b : m.c;
        unsigned n = log_format(&m, wide);
        if (n > capacity - used) {
            if (used)
                break;
            save(a[5], 4, 0);
            save(a[6], 4, n);
            return error(122);
        }
        memcpy(access_at(a[3] + used, n, W), m.data, n);
        used += n;
        cursor->last = m.a;
        if (m.a == end || capacity - used < LogHeader + 8)
            break;
        serial = back ? m.a - 1 : m.a + 1;
    }
    save(a[5], 4, used);
    return 1;
}
static u64 event_log_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiRegisterEventSourceW:
    case ApiRegisterEventSourceA:
    case ApiOpenEventLogW:
    case ApiOpenEventLogA: {
        int wide = id == ApiOpenEventLogW || id == ApiRegisterEventSourceW;
        int read = id == ApiOpenEventLogW || id == ApiOpenEventLogA;
        if (a[0] && load(a[0], wide ? 2 : 1))
            return error(50);
        Message m = {.op = LogOpen, .a = read ? LogReader : LogWriter};
        u64 name = a[1];
        if (!guest_text(&name, wide, m.data, (NameUnits - 1) * 2, &m.n) || !rpc(&m))
            return 0;
        if (read) {
            unsigned i = number_index(m.value, LogBase, LogTags);
            if (i >= OpenCount)
                fail("invalid log handle", m.value);
            log_cursors[i] = (LogCursor){.handle = m.value};
        }
        return m.value;
    }
    case ApiCloseEventLog:
    case ApiDeregisterEventSource: {
        Message m = {
            .op = LogClose, .value = a[0], .a = id == ApiCloseEventLog ? LogReader : LogWriter};
        if (!rpc(&m))
            return 0;
        if (id == ApiCloseEventLog) {
            unsigned i = number_index(a[0], LogBase, LogTags);
            if (i < OpenCount)
                log_cursors[i] = (LogCursor){0};
        }
        return 1;
    }
    case ApiNotifyChangeEventLog: {
        if (a[1] > 0xffffffffu)
            return error(6);
        Message m = {.op = LogWatch, .value = a[0], .a = a[1]};
        return rpc(&m);
    }
    case ApiGetNumberOfEventLogRecords:
    case ApiGetOldestEventLogRecord: {
        if (!a[1])
            return error(87);
        access_at(a[1], 4, W);
        Message m = {.op = LogInfo, .value = a[0]};
        if (!rpc(&m))
            return 0;
        save(a[1], 4, id == ApiGetOldestEventLogRecord ? m.b : m.a);
        return 1;
    }
    case ApiReportEventW:
    case ApiReportEventA:
        return log_report(a, id == ApiReportEventW);
    case ApiReadEventLogW:
    case ApiReadEventLogA:
        return log_read(a, id == ApiReadEventLogW);
    default:
        fail("event log API", id);
    }
}
