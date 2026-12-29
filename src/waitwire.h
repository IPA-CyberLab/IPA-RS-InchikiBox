// Only service-control and service-port waits without a deadline have
// short encodings. They carry no result pair: command and awake bits are
// already in the header. All other waiter IDs and deadlines stay intact.
_Static_assert(ThreadLimit == 8 && SystemPorts < 255, "wait mask and one-byte service port");
static unsigned pack_system_waits(Message *m) {
    unsigned mask = 0, pos = 0;
    for (unsigned off = 0; off < m->n; off += 16) {
        u64 id = decode(m->data + off, 8), until = decode(m->data + off + 8, 8);
        if (until == ~0ul && (id == CONTROL_WAIT || id - SERVICE_PORT_WAIT < SystemPorts)) {
            mask |= 1u << (off / 16);
            m->data[pos++] = id == CONTROL_WAIT ? 0 : 1 + (id - SERVICE_PORT_WAIT);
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
    if (!m->n || m->n > ThreadLimit * 16 || m->inherit >> ThreadLimit)
        return 0;
    if (!m->inherit)
        return !(m->n % 16);
    u8 data[ThreadLimit * 16];
    unsigned count = 0;
    for (unsigned pos = 0; pos < m->n; count++) {
        if (count == ThreadLimit)
            return 0;
        u8 *item = data + count * 16;
        if (m->inherit & (1u << count)) {
            unsigned code = m->data[pos++];
            if (code > SystemPorts)
                return 0;
            encode(item, 8, code ? SERVICE_PORT_WAIT + code - 1 : CONTROL_WAIT);
            encode(item + 8, 8, ~0ul);
        } else {
            if (m->n - pos < 16)
                return 0;
            memcpy(item, m->data + pos, 16);
            pos += 16;
        }
    }
    if (m->inherit >> count)
        return 0;
    m->n = count * 16;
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
