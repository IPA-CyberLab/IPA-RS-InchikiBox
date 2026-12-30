// NIN_BALLOON* callbacks share the registered message and icon's
// versioned parameter convention. Slots are one-based, zero means none.
enum { BalloonShow = 0x402, BalloonHide, BalloonTimeout, BalloonClick, BalloonSeconds = 10 };
static void balloon_event(unsigned hit, unsigned event, u64 now) {
    tray_post(hit, event, (now - session_start) / 1000000,
              event == BalloonClick ? cursor_position : 0);
}
static void balloon_dirty(void) {
    unsigned rows = TrayGap + balloon_height();
    if (rows > tray_dirty)
        tray_dirty = rows;
}
static void balloon_next(u64 now) {
    if (tray_deadline || !tray_count)
        return;
    unsigned hit = tray_queue[0];
    balloon_layout(&tray_notes[hit - 1]);
    balloon_dirty();
    tray_deadline = now + BalloonSeconds * 1000000000ul;
    balloon_event(hit, BalloonShow, now);
}
static unsigned balloon_find(unsigned hit) {
    for (unsigned i = 0; i < tray_count; i++)
        if (tray_queue[i] == hit)
            return i;
    return tray_count;
}
// A hidden or deleted icon also loses any queued notice. Do not start a
// successor until all icons of a departing HWND have been removed.
static void balloon_drop(unsigned hit, unsigned event, u64 now) {
    unsigned i = balloon_find(hit);
    if (i == tray_count)
        return;
    if (!i && tray_deadline) {
        balloon_dirty();
        tray_deadline = 0;
        if (tray_pressed == TraySlots + hit)
            tray_pressed = 0;
        if (event)
            balloon_event(hit, event, now);
    }
    for (; i + 1 < tray_count; i++)
        tray_queue[i] = tray_queue[i + 1];
    tray_queue[--tray_count] = 0;
    tray_notes[hit - 1] = (TrayNotice){0};
}
static void balloon_submit(unsigned hit, const u8 *data, unsigned kind, int realtime, u64 now) {
    if (!decode(data, 2)) {
        balloon_drop(hit, BalloonHide, now);
        balloon_next(now);
        return;
    }
    if (realtime && (tray_count > 1 || (tray_count && tray_queue[0] != hit)))
        return;
    unsigned i = balloon_find(hit);
    if (i == tray_count) {
        // At most one message per slot. Update queued text in place
        // without letting a producer jump ahead of another owner.
        tray_queue[tray_count++] = hit;
    } else if (!i) {
        // Repeated updates cannot extend the lifetime of the front slot
        // while a second application is waiting.
        balloon_drop(hit, BalloonHide, now);
        tray_queue[tray_count++] = hit;
    }
    TrayNotice *note = tray_notes + hit - 1;
    note->kind = kind & 3;
    memcpy(note->body, data, sizeof note->body);
    memcpy(note->title, data + sizeof note->body, sizeof note->title);
    balloon_next(now);
}
static void tray_check_time(u64 now, u64 *limit) {
    if (tray_deadline && now >= tray_deadline) {
        balloon_drop(tray_queue[0], BalloonTimeout, now);
        balloon_next(now);
        present_tray();
    }
    if (tray_deadline && tray_deadline < *limit)
        *limit = tray_deadline;
}
static unsigned tray_text_check(const u8 *in, unsigned units, int multiline) {
    for (unsigned i = 0; i < units; i++) {
        unsigned c = decode(in + 2 * i, 2);
        if (!c)
            return 0;
        if (multiline && (c == '\r' || c == '\n'))
            continue;
        if (c < 32 || (c >= 0xd800 && c < 0xe000))
            return 50;
    }
    return 87;
}
