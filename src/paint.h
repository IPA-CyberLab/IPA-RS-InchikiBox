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
static unsigned view_index(const GuestWindow *w) {
    return w == &window ? 0 : 1 + (unsigned)(w - children);
}
static void alter_update(GuestWindow *w, ClientRect r, int add, int erase, int recursive) {
    if (add && !client_clip(w, &r, 0))
        return;
    if (!intersect_client(&r, 0, 0, w->box.w, w->box.h))
        return;
    Message m = {.op = add ? AddUpdate : SubtractUpdate,
                 .view = view_index(w),
                 .a = r.left,
                 .b = r.top,
                 .c = r.right,
                 .value = (u32)r.bottom};
    if (w->parent)
        m.value |= ((u64)w->box.w << 32) | ((u64)w->box.h << 48);
    w->update = rpc(&m) & RegionMask;
    if (!w->update)
        w->erase = 0;
    else if (erase)
        w->erase = 1;
    if (!recursive)
        return;
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *child = ordered_child(i);
        if (!child->shown || child->parent != w->hwnd || child->unlinked)
            continue;
        int x = child->box.x, y = child->box.y;
        ClientRect translated = {r.left - x, r.top - y, r.right - x, r.bottom - y};
        alter_update(child, translated, add, add, 1);
    }
}
static void expose_window(GuestWindow *w) {
    ClientRect clip = client_rect(w);
    if (client_clip(w, &clip, !desktop))
        alter_update(w, clip, 1, 1, 1);
}
static void discard_update(GuestWindow *w) {
    if (w->update)
        alter_update(w, client_rect(w), 0, 0, 0);
}
static u64 update_request(GuestWindow *w, u64 rect, int add, int erase) {
    ClientRect r = client_rect(w);
    if (rect) {
        const u8 *p = access_at(rect, 16, R);
        r = (ClientRect){decode(p, 4), decode(p + 4, 4), decode(p + 8, 4), decode(p + 12, 4)};
    }
    alter_update(w, r, add, erase, add || rect);
    return 1;
}
static u64 new_dc(GuestWindow *w, int kind) {
    if (w->dc.id)
        return error(170);
    unsigned index = view_index(w);
    ContextDC *dc = &w->dc;
    init_dc(dc, w->box.w, w->box.h);
    dc->width = w->box.w;
    dc->height = w->box.h;
    dc->screen = index + 1;
    ClientRect r = client_rect(w);
    dc->visible = client_clip(w, &r, !desktop) ? pack_region(r.left, r.top, r.right, r.bottom) : 0;
    dc->restricted = index || dc->visible != (dc->clip & RegionMask);
    display_context[index] = dc;
    w->painting = kind != DirectDC;
    if (w->painting || dc->restricted) {
        Message m = {.op = StartClip, .view = index, .a = kind};
        if (dc->restricted) {
            PopupBox absolute;
            screen_box(w, &absolute);
            m.a |= (w->box.w << 4) | (w->box.h << 16);
            m.b = absolute.x - window.box.x;
            m.c = absolute.y - window.box.y;
            m.value = dc->visible;
        }
        dc->clip = rpc(&m);
        if (!dc->restricted && (dc->clip & RegionMask) != w->update)
            fail("inconsistent update region", w->update);
    }
    return dc->id;
}
// Publish only complete UI changes. A child may synchronously repaint its
// parent or sibling during dispatch. Pixel queries still see every write.
// Keep the root HWND, not a pointer into a potentially reused child slot.
static unsigned repaint_depth;
static u64 pending_display;
static void draw_transient(void);
static void present_display(void) {
    draw_transient();
    Message m = {.op = Present};
    rpc(&m);
}
static void finish_display(void) {
    if (!--repaint_depth && pending_display) {
        if (pending_display == window.hwnd && window.shown)
            present_display();
        pending_display = 0;
    }
}
static void close_dc(GuestWindow *w, int present) {
    flush_draw();
    unsigned index = view_index(w);
    if (w->painting || w->dc.restricted) {
        Message m = {.op = StopClip, .view = index};
        rpc(&m);
        w->painting = 0;
    }
    display_context[index] = 0;
    w->dc.id = 0;
    PopupBox box;
    if (present && desktop && screen_box(w, &box)) {
        if (repaint_depth && child_count)
            pending_display = window.hwnd;
        else
            present_display();
    }
}
static void release_drawing(GuestWindow *w) {
    if (w->dc.id)
        close_dc(w, 0);
    discard_update(w);
}
static int start_paint(GuestWindow *w, int keep) {
    u64 handle = new_dc(w, keep);
    if (!handle)
        return -1;
    int erase = w->erase;
    if (!keep)
        w->update = 0;
    w->erase = 0;
    if (erase && (keep || (w->dc.clip & RegionMask))) {
        int handled = !!call_target(w, WmErase, handle, 0);
        if (w->dc.id != handle || !w->painting)
            return -1;
        w->background_due = !handled;
    }
    return w->background_due;
}
// Position/visibility changes can send an erase before the application
// receives WM_PAINT. A missing background brush leaves PAINTSTRUCT.fErase
// set without sending a duplicate WM_ERASEBKGND at BeginPaint.
static void erase_now(GuestWindow *w) {
    if (w->update && w->erase && !w->dc.id && start_paint(w, 1) >= 0)
        close_dc(w, 0);
}
static u64 default_paint(GuestWindow *w) {
    if (w->update && start_paint(w, 0) >= 0)
        close_dc(w, 0);
    return 0;
}
static int deliver_paints(GuestWindow *w) {
    // Snapshot before entering the application; a callback may retire a
    // sibling, replace a slot or start a fresh invalidation of its own.
    repaint_depth++;
    u64 handles[ChildLimit + 1] = {w->hwnd};
    unsigned count = collect_descendants(w->hwnd, handles + 1, 0) + 1;
    for (unsigned i = 0; i < count; i++) {
        GuestWindow *v = local_window(handles[i]);
        PopupBox box;
        if (v && v->update && !v->painting && screen_box(v, &box))
            call_target(v, WmPaint, 0, 0);
    }
    finish_display();
    return 1;
}
static u64 pending_paint(void) {
    if (!window.shown)
        return 0;
    if (window.update && !window.painting)
        return window.hwnd;
    if (!child_count)
        return 0;
    u64 handles[ChildLimit];
    unsigned count = collect_descendants(window.hwnd, handles, 0);
    for (unsigned i = 0; i < count; i++) {
        GuestWindow *c = child_by_id(handles[i]);
        PopupBox box;
        if (c->update && !c->painting && screen_box(c, &box))
            return c->hwnd;
    }
    return 0;
}
static u64 paint_api(GuestWindow *w, unsigned id, const u64 *a) {
    if (running != w->owner)
        return error(5);
    switch (id) {
    case ApiGetDC:
        return new_dc(w, DirectDC);
    case ApiReleaseDC:
        if (!w->dc.id || w->painting || a[1] != w->dc.id)
            return 0;
        close_dc(w, 1);
        return 1;
    case ApiInvalidateRect:
        return update_request(w, a[1], 1, !!(u32)a[2]);
    case ApiValidateRect:
        return update_request(w, a[1], 0, 0);
    case ApiGetUpdateRect:
        if (a[1])
            write_rect(a[1], w->update);
        if ((u32)a[2] && w->update && w->erase) {
            if (start_paint(w, 1) < 0)
                return 0;
            close_dc(w, 0);
        }
        return !!w->update;
    case ApiUpdateWindow:
        return deliver_paints(w);
    case ApiBeginPaint: {
        access_at(a[1], 72, W);
        int erase = start_paint(w, 0);
        if (erase < 0)
            return 0;
        u8 *p = access_at(a[1], 72, W);
        memset(p, 0, 72);
        encode(p, 8, w->dc.id);
        encode(p + 8, 4, erase);
        write_rect(a[1] + 12, w->dc.clip);
        return w->dc.id;
    }
    case ApiEndPaint:
        if (!w->painting || load(a[1], 8) != w->dc.id)
            return error(6);
        close_dc(w, 1);
        return 1;
    default:
        fail("unknown paint operation", id);
    }
}
// Newly exposed parent coordinates and child client coordinates are kept
// separate even if the two windows share an RGB backing store.
static void damage_parent(GuestWindow *parent, ClientRect rect) {
    if (client_clip(parent, &rect, !desktop))
        alter_update(parent, rect, 1, 1, 1);
}
static ClientRect parent_rect(PopupBox box) {
    return (ClientRect){box.x, box.y, box.x + (int)box.w, box.y + (int)box.h};
}
static void damage_difference(GuestWindow *parent, ClientRect before, ClientRect after) {
    ClientRect overlap = before;
    if (!intersect_client(&overlap, after.left, after.top, after.right, after.bottom)) {
        damage_parent(parent, before);
        return;
    }
    damage_parent(parent, (ClientRect){before.left, before.top, before.right, overlap.top});
    damage_parent(parent, (ClientRect){before.left, overlap.bottom, before.right, before.bottom});
    damage_parent(parent, (ClientRect){before.left, overlap.top, overlap.left, overlap.bottom});
    damage_parent(parent, (ClientRect){overlap.right, overlap.top, before.right, overlap.bottom});
}
static int retain_pixels(GuestWindow *w, PopupBox old, PopupBox next) {
    if (old.w != next.w || old.h != next.h || w->update || window.dc.id)
        return 0;
    GuestWindow *parent = local_window(w->parent);
    ClientRect from = parent_rect(old), to = parent_rect(next), area = client_rect(parent);
    // Fall back to repaint for overlapping siblings or partial exposure.
    if (!client_clip(parent, &area, !desktop) || from.left < area.left || from.top < area.top ||
        from.right > area.right || from.bottom > area.bottom || to.left < area.left ||
        to.top < area.top || to.right > area.right || to.bottom > area.bottom)
        return 0;
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *s = ordered_child(i);
        if (s == w || s->parent != w->parent || !s->shown)
            continue;
        ClientRect a = parent_rect(s->box), b = a;
        if (intersect_client(&a, from.left, from.top, from.right, from.bottom) ||
            intersect_client(&b, to.left, to.top, to.right, to.bottom))
            return 0;
    }
    PopupBox screen;
    screen_box(parent, &screen);
    int x = screen.x - window.box.x, y = screen.y - window.box.y;
    flush_draw();
    Message m = {.op = BlitWithin,
                 .a = x + next.x,
                 .b = y + next.y,
                 .c = pair16(next.w, next.h),
                 .value = 0xccul | ((u64)(x + old.x) << 32) | ((u64)(y + old.y) << 48)};
    if (rpc(&m) != old.w * old.h)
        fail("incomplete child move", w->hwnd);
    return 1;
}
static void relocate_child(GuestWindow *w, PopupBox next, int draw) {
    PopupBox old = w->box;
    int copied = draw && retain_pixels(w, old, next);
    if (old.w != next.w || old.h != next.h)
        discard_update(w);
    w->box = next;
    if (!draw)
        return;
    GuestWindow *parent = local_window(w->parent);
    if (copied)
        damage_difference(parent, parent_rect(old), parent_rect(next));
    else {
        damage_parent(parent, parent_rect(old));
        damage_parent(parent, parent_rect(next));
    }
}
