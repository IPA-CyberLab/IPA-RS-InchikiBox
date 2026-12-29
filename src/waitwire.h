// The WaitBatch request has one unused u64 in its fixed header. Each
// byte describes a record. A zero tag uses the original 16-byte form.
// A mask distinguishes the control and service tags from normal waits.
// The broker always checks the live associations on receipt.
_Static_assert(ThreadLimit == 8 && SystemPorts < 255, "wait mask and one-byte service port");
static const u64 wait_bases[] = {WAIT_SET_BASE, PORT_WAIT_BASE, PIPE_WAIT_BASE, KEY_WAIT_BASE,
                                 NET_WAIT_BASE};
enum {
    WaitFamilies = sizeof wait_bases / sizeof *wait_bases,
    WaitClock = 1 + ThreadLimit * WaitFamilies,
    WaitControl = WaitClock + 1,
    WaitService = WaitControl + 1,
    WaitFinite = 128
};
_Static_assert(WaitService + SystemPorts <= WaitFinite, "wire tag width");
// Keep the original one-byte charge for every control or port entry
// even though these records no longer need a second pipe transfer.
static unsigned system_wait_charge(unsigned mask) {
    unsigned bytes = 0;
    while (mask) {
        ++bytes;
        mask &= mask - 1;
    }
    return bytes;
}
static int passive_rpc(unsigned op) {
    return op == Timestamp || op == FileTimeNow || op == ReadMedia || op == ReadPackage;
}
static unsigned wait_tag(u64 id) {
    if (!id)
        return WaitClock;
    for (unsigned j = 0; j < WaitFamilies; j++)
        if (id - wait_bases[j] < ThreadLimit)
            return 1 + j * ThreadLimit + (unsigned)(id - wait_bases[j]);
    return 0;
}
// A nonzero key identifies one ordered set of infinite, nonblocking
// probes. Never grant a hint for a deadline or an external input source.
static u64 idle_poll_key(const Message *m) {
    if (!m->a || !m->b || m->n > ThreadLimit * 16 || m->n % 16)
        return 0;
    u64 key = 0;
    for (unsigned off = 0; off < m->n; off += 16) {
        u64 id = decode(m->data + off, 8);
        if (decode(m->data + off + 8, 8) != ~0ul)
            return 0;
        unsigned tag = id == CONTROL_WAIT ? WaitControl : wait_tag(id);
        if (!tag || (tag > ThreadLimit * 2 && id != CONTROL_WAIT))
            return 0;
        key |= (u64)tag << (off / 2);
    }
    return key;
}
static unsigned pack_system_waits(Message *m) {
    unsigned mask = 0, pos = 0;
    m->value = 0;
    for (unsigned off = 0; off < m->n; off += 16) {
        u64 id = decode(m->data + off, 8), until = decode(m->data + off + 8, 8);
        unsigned tag = wait_tag(id);
        if (tag) {
            if (until != ~0ul) {
                tag |= WaitFinite;
                encode(m->data + pos, 8, until);
                pos += 8;
            }
            m->value |= (u64)tag << (8 * (off / 16));
        } else if (until == ~0ul && (id == CONTROL_WAIT || id - SERVICE_PORT_WAIT < SystemPorts)) {
            mask |= 1u << (off / 16);
            unsigned code = id == CONTROL_WAIT ? WaitControl :
                            WaitService + (unsigned)(id - SERVICE_PORT_WAIT);
            m->value |= (u64)code << (8 * (off / 16));
        } else {
            if (pos != off)
                memmove(m->data + pos, m->data + off, 16);
            pos += 16;
        }
    }
    m->n = pos;
    m->inherit = mask;
    return mask;
}
// Expand in private broker memory before looking up any ports, consuming
// signals, or validating the issuer against the current service group.
static int expand_system_waits(Message *m) {
    if (m->n > ThreadLimit * 16 || m->inherit >> ThreadLimit)
        return 0;
    if (!m->inherit && !m->value)
        return m->n && !(m->n % 16);
    u8 data[ThreadLimit * 16];
    unsigned count = 0;
    u64 tags = m->value;
    for (unsigned pos = 0; pos < m->n || tags; count++, tags >>= 8) {
        if (count == ThreadLimit)
            return 0;
        unsigned tag = (u8)tags;
        u8 *item = data + count * 16;
        if (m->inherit & (1u << count)) {
            if (tag < WaitControl || tag >= WaitService + SystemPorts)
                return 0;
            encode(item, 8, tag == WaitControl ? CONTROL_WAIT : SERVICE_PORT_WAIT + tag - WaitService);
            encode(item + 8, 8, ~0ul);
        } else if (tag) {
            unsigned code = tag & ~WaitFinite;
            if (!code || code > WaitClock)
                return 0;
            u64 id = 0, until = ~0ul;
            if (code != WaitClock)
                id = wait_bases[(code - 1) / ThreadLimit] + (code - 1) % ThreadLimit;
            if (tag & WaitFinite) {
                if (m->n - pos < 8)
                    return 0;
                until = decode(m->data + pos, 8);
                pos += 8;
                if (until == ~0ul)
                    return 0;
            }
            encode(item, 8, id);
            encode(item + 8, 8, until);
        } else {
            if (m->n - pos < 16)
                return 0;
            memcpy(item, m->data + pos, 16);
            pos += 16;
        }
    }
    if (!count || m->inherit >> count)
        return 0;
    m->n = count * 16;
    m->value = 0;
    memcpy(m->data, data, m->n);
    return 1;
}
static void pack_wait_results(Message *m, const u8 *results) {
    unsigned pos = 0;
    for (unsigned i = 0; i < m->n / 16; i++) {
        if (m->inherit & (1u << i))
            continue;
        memcpy(m->data + pos, results + i * 8, 8);
        pos += 8;
    }
    m->n = pos;
}
static int expand_wait_results(Message *m, unsigned mask, unsigned count) {
    if (m->inherit != mask || count > ThreadLimit || mask >> count)
        return 0;
    unsigned pos = m->n;
    if (pos > count * 8 || pos % 8)
        return 0;
    for (unsigned i = count; i; --i) {
        u8 *result = m->data + (i - 1) * 8;
        if (mask & (1u << (i - 1)))
            memset(result, 0, 8);
        else {
            if (pos < 8)
                return 0;
            pos -= 8;
            if (result != m->data + pos)
                memmove(result, m->data + pos, 8);
        }
    }
    m->n = count * 8;
    return !pos;
}
