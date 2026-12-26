// This process may view a clipboard block only until CloseClipboard or
// EmptyClipboard. Enforce read-only access after ownership transfer.
static u64 clip_handle;
static int clip_window;
static u64 call_window(u32 message, u64 wp, u64 lp);
static void drop_view(void) {
    if (!clip_handle)
        return;
    Block *b = by_handle(clip_handle);
    if (b && b->owned)
        discard(b);
    clip_handle = 0;
}
static void clipboard_window_gone(void) {
    if (clip_window) {
        Message msg = {.op = ClipWindowGone};
        rpc(&msg);
        clip_window = 0;
        drop_view();
    }
}
static u64 clipboard_api(unsigned id, const u64 *a, u64 hwnd) {
    Message m = {0};
    switch (id) {
    case ApiOpenClipboard:
        if (a[0] && a[0] != hwnd)
            return error(1400);
        m.op = ClipOpen;
        m.a = !!a[0];
        if (!rpc(&m))
            return 0;
        if (m.a)
            clip_window = 1;
        return 1;
    case ApiCloseClipboard:
    case ApiEmptyClipboard:
        if (clip_handle && by_handle(clip_handle)->locks)
            return error(212);
        m.op = id == ApiCloseClipboard ? ClipClose : ClipEmpty;
        if (!rpc(&m))
            return 0;
        if (m.op == ClipEmpty && m.a)
            call_window(0x307, 0, 0);
        drop_view();
        return 1;
    case ApiGetClipboardSequenceNumber:
        m.op = ClipSequence;
        return rpc(&m);
    }
    if ((u32)a[0] != UnicodeText)
        fail("unsupported clipboard format", a[0]);
    if (id == ApiIsClipboardFormatAvailable) {
        m.op = ClipAvailable;
        return rpc(&m);
    }
    if (id == ApiSetClipboardData) {
        if (!a[1])
            fail("clipboard delayed rendering", 0);
        Block *b = by_handle(a[1]);
        if (!b || b->kind != GlobalMovable || b->owned)
            return error(InvalidHandle);
        if (b->locks || (clip_handle && by_handle(clip_handle)->locks))
            return error(212);
        m.op = ClipPut;
        for (unsigned i = 0; i + 2 <= b->size && i + 2 <= FileBytes; i += 2) {
            u64 c = load(address_of(b) + i, 2);
            encode(m.data + i, 2, c);
            if (!c) {
                m.n = i + 2;
                break;
            }
        }
        if (!m.n)
            return error(87);
        if (!rpc(&m))
            return 0;
        b->owned = 1;
        drop_view();
        return clip_handle = a[1];
    }
    if (id == ApiGetClipboardData) {
        if (clip_handle)
            return clip_handle;
        m.op = ClipRead;
        m.n = FileBytes;
        if (!rpc(&m))
            return 0;
        Block *b = allocate(m.n, GlobalMovable);
        if (!b)
            return error(8);
        memcpy(pool + b->offset, m.data, m.n);
        b->owned = 1;
        return clip_handle = b->handle;
    }
    fail("unsupported clipboard API", id);
}
