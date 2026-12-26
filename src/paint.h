// The worker retains only the pending bounding box. Pixel-level clipping is
// maintained independently by the broker in the owning client's slot.
// A display list belongs to the sole outstanding window DC. Successful
// recording snapshots all arguments, so deleting a brush or overwriting
// a string after the API returns cannot affect the rendered pixels.
static Message pending_draw;
static unsigned batch_limits[ThreadLimit];
static unsigned batch_limit(void) {
    return batch_limits[running] ? batch_limits[running] : 20;
}
static int flush_draw(void) {
    u32 count = pending_draw.a;
    if (!count)
        return 1;
    pending_draw.op = RenderList;
    u64 done = rpc(&pending_draw);
    pending_draw.a = pending_draw.n = 0;
    if (done != count)
        fail("incomplete drawing", done);
    return 1;
}
static int record_draw(const Message *m) {
    if (!append_draw(&pending_draw, m)) {
        flush_draw();
        if (!append_draw(&pending_draw, m))
            fail("drawing too large", m->n);
    }
    if (pending_draw.a >= batch_limit())
        return flush_draw();
    return pending_draw.a != 0;
}
static void write_rect(u64 ptr, u64 box) {
    u8 *out = access_at(ptr, 16, W);
    for (unsigned i = 0; i < 4; i++)
        encode(out + i * 4, 4, (box >> (12 * i)) & 4095);
}
static u64 update_area(u64 rect, int add, int erase) {
    Message m = {.op = add ? AddUpdate : SubtractUpdate, .c = window.box.w, .value = window.box.h};
    if (rect) {
        const u8 *p = access_at(rect, 16, R);
        m.a = decode(p, 4);
        m.b = decode(p + 4, 4);
        m.c = decode(p + 8, 4);
        m.value = decode(p + 12, 4);
    }
    window.update = rpc(&m) & RegionMask;
    if (!window.update)
        window.erase = 0;
    else if (erase)
        window.erase = 1;
    return 1;
}
static void new_dc(void) {
    if (window.dc.id)
        fail("DC quota", window.hwnd);
    init_dc(&window.dc, window.box.w, window.box.h);
}
static void close_dc(int present) {
    flush_draw();
    if (window.painting) {
        Message m = {.op = StopClip};
        rpc(&m);
        window.painting = 0;
    }
    window.dc.id = 0;
    if (present && window.shown) {
        Message m = {.op = Present};
        rpc(&m);
    }
}
static int start_paint(int keep) {
    new_dc();
    Message m = {.op = StartClip, .a = keep};
    window.painting = 1;
    window.dc.clip = rpc(&m);
    if ((window.dc.clip & RegionMask) != window.update)
        fail("inconsistent update region", window.update);
    int erase = window.erase;
    if (!keep)
        window.update = 0;
    window.erase = 0;
    if (erase && !call_window(WmErase, window.dc.id, 0)) {
        if (keep)
            window.erase = 1;
        return 1;
    }
    return 0;
}
static u64 paint_api(unsigned id, const u64 *a) {
    if (running != window.owner)
        return error(5);
    switch (id) {
    case ApiInvalidateRect:
        return update_area(a[1], 1, !!(u32)a[2]);
    case ApiValidateRect:
        return update_area(a[1], 0, 0);
    case ApiGetUpdateRect:
        if (a[1])
            write_rect(a[1], window.update);
        if ((u32)a[2] && window.update && window.erase) {
            start_paint(1);
            close_dc(0);
        }
        return !!window.update;
    case ApiUpdateWindow:
        if (window.shown && window.update)
            call_window(WmPaint, 0, 0);
        return 1;
    case ApiBeginPaint: {
        access_at(a[1], 72, W);
        int erase = start_paint(0);
        // The background callback may have invalidated the original buffer.
        u8 *p = access_at(a[1], 72, W);
        memset(p, 0, 72);
        encode(p, 8, window.dc.id);
        encode(p + 8, 4, erase);
        write_rect(a[1] + 12, window.dc.clip);
        return window.dc.id;
    }
    case ApiEndPaint:
        if (!window.painting || load(a[1], 8) != window.dc.id)
            return error(6);
        close_dc(1);
        return 1;
    default:
        fail("unknown paint operation", id);
    }
}
