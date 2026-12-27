// Modal popup tracking runs on the owning UI thread. There is no
// privileged popup HWND. All notifications go to a revalidated owner.
static u64 finish_popup_tracking(void) {
    if (window.hwnd && window.owner == running) {
        if (popup_loop.active && bar_session.index == ContextPanel) {
            popup_loop.cancel = 1;
            return 1;
        }
        if (bar_session.hwnd) {
            end_bar(0);
            return 1;
        }
        if (menu_input.hwnd) {
            finish_menu(0, 0);
            return 1;
        }
        // The request is idempotent on the owning UI thread. There is
        // no pending cancellation to apply to the next tracking loop.
        return !popup_loop.active;
    }
    return 0;
}
static int popup_posted(u64 hwnd) {
    MessageQueue *q = queues + running;
    // Preserve WM_QUIT and unrelated posted events for the outer loop.
    if (q->quit_pending) {
        popup_loop.cancel = 1;
        return 1;
    }
    for (unsigned i = 0; i < q->count; i++) {
        Posted item = q->items[i];
        u32 m = item.message;
        if (m == WmQuit) {
            popup_loop.cancel = 1;
            return 1;
        }
        if (m == TimerMessage && item.kind == QsTimer) {
            // Only an actual generated WM_TIMER reaches a TIMERPROC.
            dequeue_item(q, i);
            q->last_time = item.time;
            q->last_point = item.point;
            if (item.lp)
                timer_callback(item.hwnd, item.wp, item.lp);
            else if (item.hwnd) {
                GuestWindow *w = local_window(item.hwnd);
                if (w && w->owner == running)
                    call_target(w, TimerMessage, item.wp, 0);
            }
            return 1;
        }
        if (item.hwnd != hwnd)
            continue;
        if (m != WmKeyDown && m != WmKeyUp && m != WmSysKeyDown && m != WmSysKeyUp &&
            m != Character && m != WmSysChar && m != 0x1f && !(m >= 0x200 && m <= 0x205))
            continue;
        dequeue_item(q, i);
        q->last_time = item.time;
        q->last_point = item.point;
        // A posted virtual letter is translated to a character at
        // the tail, after other keys already waiting in the queue.
        if ((m == WmKeyDown || m == WmSysKeyDown) &&
            ((item.wp >= 'A' && item.wp <= 'Z') || (item.wp >= '0' && item.wp <= '9'))) {
            if (!post_translation(hwnd, m, item.wp, item.lp)) {
                popup_loop.failed = 1816;
                popup_loop.cancel = 1;
            }
            return 1;
        }
        u32 pt = item.lp;
        if (m >= 0x200 && m <= 0x205)
            pt = pair16(window.box.x + (short)pt, window.box.y + (short)(pt >> 16));
        bar_event(m == WmSysKeyDown ? WmKeyDown : m == WmSysChar ? Character : m, item.wp, pt);
        return 1;
    }
    return 0;
}
static u64 track_popup(unsigned id, const u64 *a) {
    int extended = id == ApiTrackPopupMenuEx;
    u64 token = a[0], hwnd = a[extended ? 4 : 5];
    u32 flags = a[1];
    int x = (int)a[2], y = (int)a[3];
    if (!hwnd || hwnd != window.hwnd)
        return error(1400);
    if (window.owner != running)
        return error(5);
    AppMenu *m = app_menu(token);
    if (!m)
        return error(InvalidMenu);
    if (popup_loop.active || bar_session.hwnd || menu_input.hwnd || tracking.hwnd)
        return error(1446);
    if (!m->popup || !m->count || !valid_alignment(flags & DropAlign) || x != (short)x ||
        y != (short)y)
        return error(87);
    if (flags & ~(DropAlign | TrackRightButton | TrackNoNotify | TrackReturn | TrackNoAnimation))
        return error(50);
    if (extended && a[5]) {
        if (load(a[5], 4) != 20)
            return error(87);
        return error(50); // TPMPARAMS.rcExclude
    }
    if (!window.shown || window.disabled || !window.active || !window.front || window.destroying ||
        (window.style & MinimizedStyle) || (desktop && !workspace) || capture_window)
        return error(50);
    take_pointer(&window);
    if (window.hwnd != hwnd || capture_window != hwnd)
        return error(5);
    u32 cycle = new_menu_cycle();
    memset(&popup_loop, 0, sizeof popup_loop);
    popup_loop.active = 1;
    // EndMenu from an initialization callback requests cancellation
    // when initialization has completed. Destruction still aborts it.
    popup_loop.initializing = 1;
    bar_session.hwnd = hwnd;
    bar_session.handle = token;
    bar_session.index = ContextPanel;
    bar_session.cycle = cycle;
    bar_session.anchor = pair16(x, y);
    bar_session.flags = flags;
    if (!(flags & TrackNoNotify)) {
        call_window(WmEnterMenuLoop, 1, 0);
        if (bar_alive(cycle))
            call_window(WmInitMenu, token, 0);
    }
    if (bar_alive(cycle)) {
        bar_session.panes[0] = (TrackedPane){token, 0};
        bar_session.depth = 1;
        if (!(flags & TrackNoNotify))
            call_window(WmInitMenuPopup, token, 0);
    }
    popup_loop.initializing = 0;
    if (retain_bar(cycle) && !draw_choices()) {
        popup_loop.failed = 1;
        end_bar(0);
    }
    while (retain_bar(cycle)) {
        if (popup_posted(hwnd))
            continue;
        u64 deadline = message_timer((u64[]){0, 0, 0, 0});
        if (!deadline)
            continue;
        if (thread_memory != (1u << running) || (!workspace && deadline == ~0ul)) {
            // Don't hang a headless caller or block another guest thread.
            popup_loop.failed = 1;
            end_bar(0);
            break;
        }
        Message request = {.op = Key, .b = deadline == ~0ul ? 0 : 2};
        u64 key;
        if (!consume_notice(&request, &key) && bar_alive(cycle)) {
            if (!key && !request.a && modal_wait(deadline))
                continue;
            if (request.a == WmKeyDown || request.a == WmKeyUp)
                key_transition(queues + running, key, request.a == WmKeyUp);
            bar_event(request.a ? request.a : WmKeyDown, key, request.b);
        }
    }
    popup_loop.active = 0;
    if (popup_loop.failed)
        return error(popup_loop.failed == 1 ? 50 : popup_loop.failed);
    last_error = 0;
    return flags & TrackReturn ? popup_loop.result : 1;
}
