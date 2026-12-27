// The worker retains only the pending bounding box. Pixel-level clipping is
// maintained independently by the broker in the owning client's slot.
// A display list belongs to exactly one window DC. Successful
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
static int record_draw(ContextDC *dc, const Message *m) {
    if (pending_draw.view != dc->screen - 1) {
        flush_draw();
        pending_draw.view = dc->screen - 1;
    }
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
