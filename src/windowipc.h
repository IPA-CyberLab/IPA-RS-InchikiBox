// Marshal UTF-16 code units explicitly. Pointers in COPYDATASTRUCT refer
// exclusively to the caller's address space and never cross the pipe.
_Static_assert(2 * WindowLabelBytes + WindowClassBytes <= sizeof(((Message *)0)->data),
               "both UTF-16 labels and the immutable window description must fit");
static unsigned put_label(u8 *out, const u16 *s) {
    unsigned n = 0;
    while (n < WindowLabelBytes && s[n / 2]) {
        encode(out + n, 2, s[n / 2]);
        n += 2;
    }
    return n;
}
static u32 creator_stamp(const GuestWindow *w) {
    return pair16(w->klass->atom, exe.subsystem_version > 0x500 ? 0x500 : exe.subsystem_version);
}
static u64 publish_window(u64 title) {
    Message m = {.op = PublishWindow,
                 .value = window.disabled | (window.ansi << 1),
                 .b = running,
                 .c = pair16(window.outer.x, window.outer.y),
                 .inherit = pair16(window.outer.w, window.outer.h)};
    wide_name(window.title, title);
    m.a = put_label(m.data, window.klass->name);
    m.n = m.a + put_label(m.data + m.a, window.title);
    encode(m.data + m.n, 4, creator_stamp(&window));
    encode(m.data + m.n + 4, 4, window.style);
    encode(m.data + m.n + 8, 4, window.extended);
    m.n += WindowClassBytes;
    return rpc(&m);
}
static void forget_window(void) {
    Message request = {.op = RetireWindow, .value = window.hwnd};
    if (window.hwnd && !rpc(&request))
        fail("window retirement", window.hwnd);
    if (window.hwnd)
        window.klass->windows--;
    window.hwnd = 0;
    window.active = window.focused = window.front = 0;
}
static u64 find_window(u64 after, u64 name, u64 title) {
    Message m = {.op = SearchWindow, .value = after, .c = !!name + 2 * !!title};
    u16 s[64];
    if (name) {
        if (name < 65536) {
            WindowClass *c = class_by_atom(name);
            if (!c)
                return 0;
            m.a = put_label(m.data, c->name);
        } else {
            wide_name(s, name);
            m.a = put_label(m.data, s);
        }
    }
    wide_name(s, title);
    m.n = m.a + put_label(m.data + m.a, s);
    return rpc(&m);
}
static unsigned copy_label(const u16 *s, u64 destination, int count) {
    if (count <= 0)
        return 0;
    unsigned i = 0;
    while (s[i] && i + 1 < (unsigned)count) {
        save(destination + 2 * i, 2, s[i]);
        i++;
    }
    save(destination + 2 * i, 2, 0);
    return i;
}
static u64 query_label(unsigned id, const u64 *a) {
    GuestWindow *w = local_window(a[0]);
    if (w && id == ApiGetClassNameW) {
        if ((int)a[2] < 2)
            return error(122);
        return copy_label(w->klass->name, a[1], a[2]);
    }
    if (w && running == w->owner) {
        if (id == ApiGetWindowTextLengthW)
            return call_target(w, WmTextLength, 0, 0);
        return call_target(w, WmGetText, (u32)a[2], a[1]);
    }
    Message m = {.op = ReadCaption, .value = a[0], .a = id == ApiGetClassNameW};
    if (!rpc(&m))
        return 0;
    if (id == ApiGetWindowTextLengthW)
        return m.n / 2;
    if (id == ApiGetClassNameW && (int)a[2] < 2)
        return error(122);
    u16 s[64];
    for (unsigned i = 0; i < m.n / 2; i++)
        s[i] = decode(m.data + 2 * i, 2);
    s[m.n / 2] = 0;
    return copy_label(s, a[1], a[2]);
}
static u64 set_caption(u64 ptr) {
    Message m = {.op = RenameWindow, .value = window.hwnd};
    u16 title[64];
    unsigned length = wide_name(title, ptr);
    m.n = put_label(m.data, title);
    if (!rpc(&m))
        return 0;
    memcpy(window.title, title, 2 * (length + 1));
    return 1;
}
static u64 send_packet(const u64 *a, int async, int timed) {
    Message m = {.op = async ? PostWindow : SendWindow, .value = a[0], .a = a[1], .n = 16};
    if (timed) {
        // The broker cannot dispatch a nested call to the blocked sender.
        if (!((u32)a[4] & 1) || ((u32)a[4] & ~0x21u) || (u32)a[5] > 5000)
            return error(50);
        m.b = (a[4] & 0x20) ? 2 : 1;
        m.c = a[5];
    }
    encode(m.data, 8, a[2]);
    if (m.a == CopyWindowData) {
        if (async)
            return error(1159);
        u8 header[24];
        copy_buffer(a[3], header, sizeof header, R);
        unsigned n = decode(header + 8, 4);
        if (n > WindowPayload)
            return error(87);
        encode(m.data + 8, 8, decode(header, 8));
        copy_buffer(decode(header + 16, 8), m.data + 16, n, R);
        m.n += n;
    } else
        encode(m.data + 8, 8, a[3]);
    u64 result = rpc(&m);
    if (!timed)
        return result;
    if (!m.inherit)
        return 0;
    if (a[6])
        save(a[6], 8, result);
    return 1;
}
static u64 send_window(const u64 *a, int async) {
    return send_packet(a, async, 0);
}
// Synchronous messages run the window procedure before GetMessage or
// PeekMessage returns. Posted messages enter the normal filterable queue.
static void dispatch_inbox(int sent_only) {
    Message m = {.op = ReceiveWindow, .value = window.hwnd, .a = sent_only};
    u64 kind = rpc(&m);
    if (!kind)
        return;
    if (window.incoming || m.n < 16 || kind > 2)
        fail("window delivery", m.a);
    u64 wp = decode(m.data, 8), lp = decode(m.data + 8, 8);
    if (kind == 2) {
        if (!post_at(running, window.hwnd, m.a, wp, lp, m.b))
            fail("peer post queue full", m.a);
        return;
    }
    u8 wire[24 + WindowPayload];
    if (m.a == CopyWindowData) {
        memset(wire, 0, 24);
        encode(wire, 8, lp);
        encode(wire + 8, 4, m.n - 16);
        encode(wire + 16, 8, m.n == 16 ? 0 : WINDOW_INPUT + 24);
        memcpy(wire + 24, m.data + 16, m.n - 16);
        incoming_bytes = wire;
        incoming_length = 24 + m.n - 16;
        lp = WINDOW_INPUT;
    }
    window.incoming = 1;
    u64 result = call_window(m.a, wp, lp);
    window.incoming = 0;
    incoming_bytes = 0;
    incoming_length = 0;
    Message answer = {.op = AnswerWindow, .value = result};
    if (!rpc(&answer))
        fail("window reply rejected", m.a);
}
