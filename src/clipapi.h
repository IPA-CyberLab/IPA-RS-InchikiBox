// Explicit data has a stable handle in one open epoch. Synthesized text
// gets a separate read-only view on every call, kept until close. Guest
// pointers never travel over IPC.
typedef struct {
    u32 format;
    u64 handle;
} ClipView;
enum { ClipViewLimit = ClipFormatLimit + 32 };
static ClipView clip_views[ClipViewLimit];
static int clip_window;
static u64 call_window(u32 message, u64 wp, u64 lp);
static ClipView *clip_view(u32 format) {
    ClipView *empty = 0;
    for (unsigned i = 0; i < ClipViewLimit; i++) {
        ClipView *view = clip_views + i;
        if (view->format == format)
            return view;
        if (!view->handle)
            empty = view;
    }
    return empty;
}
static void drop_view(ClipView *view) {
    if (view->handle) {
        Block *b = by_handle(view->handle);
        if (b && b->owned)
            discard(b);
        *view = (ClipView){0};
    }
}
static void drop_clipboard(void) {
    for (unsigned i = 0; i < ClipViewLimit; i++)
        drop_view(clip_views + i);
}
static int clipboard_locked(void) {
    for (unsigned i = 0; i < ClipViewLimit; i++) {
        ClipView *view = clip_views + i;
        if (view->handle && by_handle(view->handle)->locks)
            return 1;
    }
    return 0;
}
static void clipboard_window_gone(void) {
    if (clip_window) {
        Message msg = {.op = ClipWindowGone};
        rpc(&msg);
        clip_window = 0;
        drop_clipboard();
    }
}
static int clipboard_read(Message *m, u32 format) {
    m->op = ClipRead;
    m->b = format;
    // IPC charges the requested capacity. Only pay for a large record if
    // a small bounded read actually needs more space while we hold it open.
    unsigned saved = last_error;
    m->n = 64;
    if (!rpc(m)) {
        if (last_error != 122 || m->a <= 64 || m->a > FileBytes)
            return 0;
        m->n = m->a;
        m->a = 0;
        last_error = saved;
        if (!rpc(m))
            return 0;
    }
    if (m->a == format)
        return 1;
    if (!clip_text(format) || !clip_text(m->a) || !m->n || m->n > FileBytes)
        fail("invalid synthesized clipboard format", m->a);
    if (m->a != UnicodeText && format != UnicodeText)
        return 1; // Japanese ANSI and OEM both use CP932.
    int wide = m->a == UnicodeText;
    if (wide && (m->n & 1))
        fail("invalid clipboard Unicode length", m->n);
    Conversion c = {m->data,
                    m->n / (wide ? 2 : 1),
                    FileBytes / (wide ? 1 : 2),
                    Japanese,
                    wide ? 0x400u : 0u,
                    wide,
                    {'?'},
                    1};
    Converted result = transcode(&c, nls_work.bytes);
    if (result.status)
        return error(result.status);
    m->n = result.written * (wide ? 1 : 2);
    memcpy(m->data, nls_work.bytes, m->n);
    return 1;
}
static u32 clipboard_formats(unsigned id, const u64 *a) {
    Message m = {.op = ClipFormats};
    if (!rpc(&m))
        return 0;
    if ((m.n & 3) || m.n > 4 * ClipFormatLimit)
        fail("invalid clipboard format list", m.n);
    unsigned n = m.n / 4;
    if (id == ApiCountClipboardFormats)
        return n;
    if (id == ApiGetUpdatedClipboardFormats) {
        if (!a[2])
            return error(87);
        save(a[2], 4, n);
        if ((u32)a[1] < n)
            return error(122);
        if (n) {
            if (!a[0])
                return error(87);
            memcpy(access_at(a[0], m.n, W), m.data, m.n);
        }
        return 1;
    }
    if (!n)
        return 0;
    if ((int)a[1] < 0 || (u32)a[1] > 65536 || (!a[0] && (u32)a[1])) {
        error(87);
        return ~0u;
    }
    for (unsigned i = 0; i < (u32)a[1]; i++) {
        u32 format = load(a[0] + 4 * i, 4);
        for (unsigned j = 0; j < n; j++)
            if (decode(m.data + 4 * j, 4) == format)
                return format;
    }
    return ~0u;
}
// A child is a one-based slot in the worker's window, never a broker
// window ID. Distinguish its open from a repeated open by its parent.
static int clipboard_open(u64 owner, unsigned child) {
    Message m = {.op = ClipOpen, .a = !!owner, .c = running, .view = child};
    if (!rpc(&m))
        return 0;
    if (owner)
        clip_window = 1;
    return 1;
}
static u64 clipboard_api(unsigned id, const u64 *a, u64 hwnd) {
    Message m = {0};
    switch (id) {
    case ApiOpenClipboard:
        if (a[0] && a[0] != hwnd)
            return error(1400);
        return clipboard_open(a[0], 0);
    case ApiCloseClipboard:
    case ApiEmptyClipboard:
        if (clipboard_locked())
            return error(212);
        m.op = id == ApiCloseClipboard ? ClipClose : ClipEmpty;
        if (!rpc(&m))
            return 0;
        drop_clipboard();
        if (m.op == ClipEmpty && m.a)
            call_window(0x307, 0, 0);
        return 1;
    case ApiGetClipboardSequenceNumber:
        m.op = ClipSequence;
        return rpc(&m);
    case ApiAddClipboardFormatListener:
    case ApiRemoveClipboardFormatListener:
        if (!hwnd || a[0] != hwnd)
            return error(1400);
        m.op = ClipListen;
        m.a = id == ApiAddClipboardFormatListener;
        return rpc(&m);
    case ApiGetOpenClipboardWindow:
    case ApiGetClipboardOwner:
        m.op = ClipWindows;
        m.a = id == ApiGetClipboardOwner;
        return rpc(&m);
    case ApiCountClipboardFormats:
    case ApiGetUpdatedClipboardFormats:
    case ApiGetPriorityClipboardFormat:
        return clipboard_formats(id, a);
    case ApiEnumClipboardFormats:
    case ApiIsClipboardFormatAvailable:
        m.op = id == ApiEnumClipboardFormats ? ClipNext : ClipAvailable;
        m.b = a[0];
        return rpc(&m);
    case ApiRegisterClipboardFormatA:
    case ApiRegisterClipboardFormatW: {
        u64 address = a[0];
        m.op = ClipFormatName;
        m.a = AtomAdd;
        if (!guest_text(&address, id == ApiRegisterClipboardFormatW, m.data, AtomBytes, &m.n))
            return 0;
        return rpc(&m);
    }
    case ApiGetClipboardFormatNameA:
    case ApiGetClipboardFormatNameW:
        m.op = ClipFormatName;
        m.a = AtomRead;
        m.b = a[0];
        if (!rpc(&m))
            return 0;
        if ((int)a[2] == 1)
            return error(122);
        return atom_output(&m, id == ApiGetClipboardFormatNameW, a[1], (int)a[2]);
    }
    u32 format = a[0];
    ClipView *view = clip_view(format);
    if (!format)
        return error(87);
    if (!view)
        return error(8);
    if (id == ApiSetClipboardData) {
        if (!a[1])
            fail("clipboard delayed rendering", 0);
        Block *b = by_handle(a[1]);
        if (!b || b->kind != GlobalMovable || b->owned)
            return error(InvalidHandle);
        if (b->locks || (view->handle && by_handle(view->handle)->locks))
            return error(212);
        m.op = ClipPut;
        m.b = format;
        if (clip_text(format)) {
            unsigned step = format == UnicodeText ? 2 : 1;
            for (unsigned i = 0; i + step <= b->size && i + step <= FileBytes; i += step) {
                u64 c = load(address_of(b) + i, step);
                encode(m.data + i, step, c);
                if (!c) {
                    m.n = i + step;
                    break;
                }
            }
            if (!m.n)
                return error(87);
        } else {
            if (format != ClipLocale && format - AtomFirst >= AtomSlots)
                return error(50);
            if (!b->size || b->size > FileBytes)
                return error(122);
            m.n = b->size;
            memcpy(m.data, access_at(address_of(b), b->size, R), b->size);
        }
        if (!rpc(&m))
            return 0;
        b->owned = 1;
        drop_view(view);
        *view = (ClipView){format, a[1]};
        return view->handle;
    }
    if (id == ApiGetClipboardData) {
        if (view->handle)
            return view->handle;
        if (!clipboard_read(&m, format))
            return 0;
        Block *b = allocate(m.n, GlobalFixed);
        if (!b)
            return error(8);
        memcpy(pool + b->offset, m.data, m.n);
        b->owned = 1;
        *view = (ClipView){m.a == format ? format : 0, b->handle};
        return view->handle;
    }
    fail("unsupported clipboard API", id);
}
