// Per-broker classic event logs. No path, server or event source supplied by
// a guest can select a host facility. The System log has no guest writer.
#include "guestnames.h"
enum {
    LogBase = 0xa0000,
    LogReader = 1,
    LogWriter = 2,
    LogEntries = 16,
    LogInsertions = 16,
    LogHeader = 56,
    LogSignature = 0x654c664c
};
typedef struct {
    u32 kind, owner, system;
    Name source;
} EventHandle;
typedef struct {
    u32 latest, count;
    u8 entries[LogEntries][FileBytes];
} EventLog;
static EventLog application_events, system_events;
static struct {
    EventHandle handles[OpenCount];
    u32 tags[OpenCount], count;
} log_table;
// Keep a reference to the event, not the guest handle number. Closing
// the log (or losing its owner) removes all subscriptions for that open.
static struct {
    const EventHandle *reader;
    SyncObject *target;
} log_waits[OpenCount];
static void log_close(EventHandle *reader) {
    for (unsigned i = 0; i < OpenCount; i++)
        if (log_waits[i].reader == reader) {
            log_waits[i].target->refs--;
            log_waits[i].reader = 0;
            log_waits[i].target = 0;
        }
    reader->kind = 0;
}
static unsigned log_watch(const EventHandle *reader, u32 event) {
    Handle *h = lookup(reader->owner, event);
    if (!h || !h->sync || h->sync->kind != OpenEvent)
        return 6;
    if (!(h->rights & CanChange))
        return 5;
    unsigned slot = OpenCount;
    for (unsigned i = 0; i < OpenCount; i++) {
        if (log_waits[i].reader == reader && log_waits[i].target == h->sync)
            return 0;
        if (!log_waits[i].reader)
            slot = i;
    }
    if (slot == OpenCount)
        return 8;
    h->sync->refs++;
    log_waits[slot].target = h->sync;
    log_waits[slot].reader = reader;
    return 0;
}
static void log_notify(const EventLog *log) {
    for (unsigned i = 0; i < OpenCount; i++)
        if (log_waits[i].reader && log_waits[i].reader->system == (log == &system_events))
            pulse_event(log_waits[i].target);
}
static void log_disconnect(unsigned owner) {
    for (unsigned i = 0; i < log_table.count; i++)
        if (log_table.handles[i].owner == owner)
            log_close(log_table.handles + i);
}
static unsigned log_open(unsigned owner, Message *m, unsigned n) {
    if ((m->a != LogReader && m->a != LogWriter) || m->b || m->c || m->view || m->value)
        return 87;
    Name name = {0};
    if (!sc_display_name(&name, m->data, n))
        return 87;
    if (name_equal_folded(&name, &(Name){u"Security"}))
        return 5;
    int system = name_equal_folded(&name, &(Name){u"System"});
    if (m->a == LogWriter && system)
        return 5;
    unsigned slot = log_table.count;
    if (slot == OpenCount) {
        for (slot = 0; slot < OpenCount; ++slot) {
            if (!log_table.handles[slot].kind && can_reuse(log_table.tags[slot], LogTags))
                break;
        }
        if (slot == OpenCount)
            return 4;
    }
    log_table.handles[slot] = (EventHandle){m->a, owner, system, name};
    m->value = issue_number(slot, LogBase, LogTags, &log_table.count, log_table.tags);
    return 0;
}
static int log_strings(const u8 *s, unsigned n, unsigned count) {
    if ((n & 1) || count > LogInsertions)
        return 0;
    for (unsigned i = 0; i < n; i += 2) {
        u32 unit = decode(s + i, 2);
        if (!unit) {
            if (!count)
                return 0;
            count--;
        } else if (unit - 0xd800 < 0x800) {
            i += 2;
            if (unit >= 0xdc00 || i >= n || decode(s + i, 2) - 0xdc00 >= 0x400)
                return 0;
        }
    }
    return !count && (!n || !decode(s + n - 2, 2));
}
// A SID in a log is just event data. Do not use it for authorization.
static int log_sid(const u8 *data, unsigned size) {
    return !size || (size >= 8 && data[0] == 1 && data[1] <= SidLimit && size == 8u + 4u * data[1]);
}
// Wire order is optional SID, counted UTF-16 strings with NULs and raw
// binary bytes. Construct the Win32 record only after every check passes.
static unsigned log_append(EventLog *log, const Name *source, u32 id, u32 kind, unsigned count,
                           const u8 *data, unsigned n, unsigned raw, unsigned sid) {
    unsigned type = kind & 0xffff;
    if (type > 16 || (type & (type - 1)) || n > FileBytes || raw > n || sid > n - raw ||
        !log_sid(data, sid) || !log_strings(data + sid, n - raw - sid, count))
        return 87;
    unsigned source_bytes = (units(source) + 1) * 2;
    if (source_bytes <= 2 || source_bytes > sizeof source->ch)
        return 87;
    unsigned start = (LogHeader + source_bytes + sizeof STATION_TEMPLATE + 3) & ~3u;
    unsigned length = ((start + n + 3) & ~3u) + 4;
    if (length > FileBytes)
        return 87;
    if (log->latest == ~0u)
        return 1502;
    u32 serial = ++log->latest;
    u8 *out = log->entries[(serial - 1) % LogEntries];
    u16 station[StationLength + 1];
    station_name(station);
    u32 seconds = utc_filetime() / 10000000ul - 11644473600ul;
    memset(out, 0, length);
    encode(out, 4, length);
    encode(out + 4, 4, LogSignature);
    encode(out + 8, 4, serial);
    encode(out + 12, 4, seconds);
    encode(out + 16, 4, seconds);
    encode(out + 20, 4, id);
    encode(out + 24, 2, type);
    encode(out + 26, 2, count);
    encode(out + 28, 2, kind >> 16);
    encode(out + 36, 4, start + sid);
    if (sid) {
        encode(out + 40, 4, sid);
        encode(out + 44, 4, start);
    }
    encode(out + 48, 4, raw);
    encode(out + 52, 4, start + n - raw);
    memcpy(out + LogHeader, source->ch, source_bytes);
    memcpy(out + LogHeader + source_bytes, station, sizeof station);
    memcpy(out + start, data, n);
    encode(out + length - 4, 4, length);
    if (log->count < LogEntries)
        log->count++;
    log_notify(log);
    return 0;
}
static unsigned log_request(unsigned owner, Message *m) {
    unsigned n = m->n;
    m->n = 0;
    if (m->op == LogOpen)
        return log_open(owner, m, n);
    unsigned i = number_index(m->value, LogBase, LogTags);
    if (i >= log_table.count || tagged_number(i, LogBase, log_table.tags) != m->value)
        return 6;
    EventHandle *h = log_table.handles + i;
    if (!h->kind || h->owner != owner)
        return 6;
    if (m->op == LogClose) {
        if (n || m->b || m->c || m->view)
            return 87;
        if (h->kind != m->a)
            return 6;
        log_close(h);
    } else if (m->op == LogReport) {
        if (h->kind != LogWriter || h->system)
            return 6;
        unsigned status = log_append(&application_events, &h->source, m->a, m->b, m->c & 0xffff,
                                     m->data, n, m->view, m->c >> 16);
        if (status)
            return status;
    } else {
        if (h->kind != LogReader)
            return 6;
        if (n || m->view)
            return 87;
        EventLog *log = h->system ? &system_events : &application_events;
        u32 oldest = log->count ? log->latest - log->count + 1 : 0;
        if (m->op == LogWatch) {
            if (m->b || m->c)
                return 87;
            unsigned status = log_watch(h, m->a);
            if (status)
                return status;
        } else if (m->op == LogInfo) {
            if (m->a || m->b || m->c)
                return 87;
            m->a = log->count;
            m->b = oldest;
        } else if (m->op == LogRead) {
            if (m->b > 1 || m->c > 1)
                return 87;
            u32 serial = m->a;
            if (!m->c && !serial)
                serial = m->b ? log->latest : oldest;
            if (!serial || serial < oldest || serial > log->latest)
                return m->c ? 87 : 38;
            const u8 *record = log->entries[(serial - 1) % LogEntries];
            m->a = serial;
            m->b = oldest;
            m->c = log->latest;
            m->n = decode(record, 4);
            memcpy(m->data, record, m->n);
        } else
            return 87;
    }
    m->value = 1;
    return 0;
}
