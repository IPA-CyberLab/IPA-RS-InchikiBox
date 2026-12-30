// MS-SCMR 35.0, SERVICE_CONTROL_STATUS_REASON_IN_PARAMSW. The comment
// limit includes its terminator. Only STOP carries a reason.
static int sc_reason_valid(u32 value) {
    u32 flags = value >> 24, major = value >> 16 & 255, minor = value & 65535;
    if (flags == 0x20)
        return major >= 0x40 && minor >= 0x100;
    return (flags == 0x10 || flags == 0x40) && major >= 1 && major <= 6 && minor >= 1 &&
           minor <= 0x17;
}
static unsigned sc_control_bytes(const Message *m) {
    return m->view ? 36 : 28;
}
// A private, customer-defined System event. Never claim a Windows SCM
// event identifier, send these strings to the host or execute a message DLL.
static unsigned sc_log_reason(const Message *reply, const Name *name) {
    unsigned bytes = 2 * (units(name) + 1);
    if (bytes > sizeof name->ch || !reply->c || reply->c > ScCommentBytes)
        return 87;
    u8 data[sizeof name->ch + ScCommentBytes + 4];
    memcpy(data, name->ch, bytes);
    memcpy(data + bytes, reply->data, reply->c);
    encode(data + bytes + reply->c, 4, reply->b);
    return log_append(&system_events, &(Name){u"InchikiBox SCM"}, 0x60000001, 4, 2, data,
                      bytes + reply->c + 4, 4, 0);
}
