// Top-level windows live only inside this broker. Both the source PID and
// the reply channel derive from the pipe that carried the request.
enum { PostedLimit = 16 };
typedef struct {
    u32 code, time;
    u8 parameters[16];
} DeskPost;
typedef struct {
    u32 id, thread, class_size, title_size, head, count, focus, deactivate, activate;
    u8 class_name[WindowLabelBytes], title[WindowLabelBytes];
    u32 class_stamp, ansi;
    u32 clip_listener, clip_deferred, session_watches;
    SavedPlacement saved;
    DeskPost posts[PostedLimit];
} DeskWindow;
static DeskWindow desk[Clients];
static struct {
    unsigned sender, issued, timed;
    u64 deadline;
} sent[Clients];
static unsigned window_serial;
// Scalar parameters only. Posted input is a message for one guest queue.
// It does not move the broker cursor or change physical button state.
static int scalar_post(unsigned message) {
    switch (message) {
    case 16:    // WM_CLOSE
    case 0x100: // WM_KEYDOWN
    case 0x101: // WM_KEYUP
    case 0x20a: // WM_MOUSEWHEEL
    case 0x102: // WM_CHAR
    case 0x200: // WM_MOUSEMOVE
    case 0x201:
    case 0x202:
    case 0x204:
    case 0x205:
        return 1;
    default:
        return 0;
    }
}
static int window_pending(unsigned owner) {
    return (sent[owner].sender && !sent[owner].issued) || desk[owner].count ||
           desk[owner].deactivate || desk[owner].activate;
}
static int title_visible(unsigned owner) {
    return workspace && owner < Clients && popup_shown[owner] && presented[owner] &&
           has_caption(popup_styles[owner].style);
}
static int caption_switch(unsigned target) {
    return keyboard_owner != target + 1 &&
           (title_visible(keyboard_owner - 1) || title_visible(target));
}
// A foreground process can launch the operator-selected child on its own
// desktop. An independent application or a later request cannot reuse this
// permission after input, a change of foreground or a withdrawn parent.
static int can_activate(unsigned owner) {
    return !keyboard_owner || keyboard_owner == owner + 1 ||
           (workspace && child_mode && owner && child_foreground == owner &&
            launched[owner].started && keyboard_owner == 1);
}
// Each window procedure executes on its own thread. Notify the previous
// queue without making the new foreground thread wait for it to pump.
static void select_foreground(unsigned owner) {
    if (no_foreground)
        return;
    unsigned previous = keyboard_owner - 1;
    if (workspace && previous < Clients && previous != owner && desk[previous].id) {
        desk[previous].activate = 0;
        desk[previous].deactivate = 1;
        input_changes[previous] |= QsSend;
    }
    desk[owner].deactivate = desk[owner].activate = 0;
    if (keyboard_owner != owner + 1)
        child_foreground = 0;
    keyboard_owner = owner + 1;
}
// Handle a trusted viewer operation separately from all guest requests.
// Traverse stable launch slots, since bringing each selected window to
// the top would make a traversal of the Z order alternate between two.
// A pointer drag must finish or be cancelled before the switch.
static unsigned switch_workspace(unsigned action, u32 *hwnd) {
    if (!workspace || buttons || tray_buttons || capture_owner || input_wait.owner)
        return Clients;
    unsigned current = foreground();
    if (action >= RequestMinimize && current < Clients) {
        if (!presented[current] || !desk[current].id)
            return Clients;
        if (action == RequestMenu && !(popup_styles[current].style & SystemMenu))
            return Clients;
        *hwnd = desk[current].id;
        if (keyboard_owner != current + 1)
            select_foreground(current);
        return current;
    }
    // All windows can be minimized. In that case start at the end or
    // beginning of the launch list and consider every slot once.
    if (action >= RequestMinimize && action != RequestRestore)
        return Clients;
    unsigned count = current == Clients ? Clients : Clients - 1;
    int forward = action != SwitchPrevious;
    if (current == Clients)
        current = forward ? Clients - 1 : 0;
    for (unsigned step = 1; step <= count; ++step) {
        unsigned offset = forward ? step : Clients - step;
        unsigned i = (current + offset) % Clients;
        unsigned parked =
            (popup_state[i] & (PopupIconic | PopupVisible)) == (PopupIconic | PopupVisible);
        if (!desk[i].id || popup_disabled[i] || (!parked && (!popup_shown[i] || !presented[i])))
            continue;
        *hwnd = desk[i].id;
        int repaint = caption_switch(i) || popup_order[0] != i;
        select_foreground(i);
        if (popup_order[0] != i)
            order_popup(i, 1);
        if (repaint)
            send_workspace();
        return i;
    }
    return Clients;
}
static void answer_window(unsigned owner, u64 result, u32 error) {
    unsigned source = sent[owner].sender - 1;
    if (source >= Clients || channels[source].pending.op != SendWindow)
        fail("missing window sender", owner);
    Channel *c = &channels[source];
    c->pending.value = result;
    c->pending.inherit = !error;
    c->pending.n = 0;
    if (error)
        c->pending.error = error;
    sent[owner].sender = sent[owner].issued = 0;
    sent[owner].timed = 0;
    sent[owner].deadline = 0;
    respond(c);
}
// On timeout the original caller becomes runnable immediately. If the
// callback has begun, consume its eventual reply before reusing the slot.
static void abandon_window(unsigned owner, u32 error) {
    unsigned issued = sent[owner].issued;
    answer_window(owner, 0, error);
    sent[owner].issued = issued;
    input_changes[owner] &= ~QsSend;
}
static void expire_window(unsigned owner, u64 now) {
    if (sent[owner].timed && now >= sent[owner].deadline)
        abandon_window(owner, 1460);
}
#include "suspendowner.h"
#include "traydesk.h"
static void retire_window(unsigned owner, int exiting) {
    if (sent[owner].sender && (exiting || !sent[owner].issued || sent[owner].timed == 2))
        abandon_window(owner, 1400);
    if (exiting)
        sent[owner].issued = 0;
    published_carets[owner] = (PublishedCaret){0};
    int redraw = workspace && popup_shown[owner] && presented[owner];
    redraw |= tray_forget(owner, desk[owner].id, exiting);
    if (exiting && suspended[owner].id) {
        redraw |= !!modal_shield[owner].w;
        abandon_owner(owner);
    }
    popup_shown[owner] = popup_disabled[owner] = presented[owner] = 0;
    if (keyboard_owner == owner + 1) {
        keyboard_owner = 0;
        child_foreground = 0;
    }
    if (workspace) {
        if (capture_owner == owner + 1)
            capture_owner = buttons = 0;
        if (input_wait.owner == owner + 1)
            input_wait.owner = 0;
        key_count[owner] = key_head[owner] = stroke_phase[owner] = 0;
        if (redraw)
            send_workspace();
    }
    if (frames && SeparatePlanes)
        frames->stride[owner] = 0;
    popup_state[owner] = 0;
    popup_styles[owner] = (FrameStyle){0};
    memset(window_bars + owner, 0, sizeof *window_bars);
    if (dropped.owner == owner + 1)
        dropped.owner = 0;
    titles[owner].count = close_dimmed[owner] = 0;
    if (shown_menu.owner == owner + 1)
        shown_menu.owner = 0;
    if (frames) {
        for (unsigned i = 0; i <= ChildLimit; i++) {
            if (frames->saved_views[owner] & (1ul << i))
                continue;
            PaintArea *p = &frames->views[owner][i];
            replace_region(&p->update, 0);
            if (!p->painting)
                replace_region(&p->clip, 0);
        }
    }
    popup_boxes[owner] = (PopupBox){0};
    memset(desk + owner, 0, sizeof *desk);
}
static unsigned desk_owner(u64 hwnd) {
    for (unsigned i = 0; i < Clients; i++)
        if (hwnd && desk[i].id == hwnd)
            return i;
    return Clients;
}
static int label_equal(const u8 *a, unsigned n, const u8 *b, unsigned size) {
    if (n != size)
        return 0;
    for (unsigned i = 0; i < n; i += 2) {
        unsigned x = decode(a + i, 2), y = decode(b + i, 2);
        if (x >= 'A' && x <= 'Z')
            x += 32;
        if (y >= 'A' && y <= 'Z')
            y += 32;
        if (x != y)
            return 0;
    }
    return 1;
}
static DeskWindow *popup_by_rank(unsigned rank) {
    unsigned slot = popup_order[rank / 2];
    return (rank & 1 ? suspended : desk) + slot;
}
static u32 window_labels(unsigned owner, Message *m, unsigned n, u64 after, FrameStyle frame) {
    if (n % 2 || m->a % 2 || m->a > n || m->a > WindowLabelBytes || n - m->a > WindowLabelBytes)
        return 87;
    unsigned title = n - m->a;
    if (m->op == PublishWindow) {
        DeskWindow *w = desk + owner;
        if (w->id || !m->a || m->b >= ThreadLimit)
            return 87;
        if (window_serial >= 0x4000)
            return 8;
        PopupBox box = m->inherit ? popup_box(m->c, m->inherit) : default_box(owner);
        if (!accepts_outer(owner, box, frame))
            return 87;
        if (frames && frames->modal[owner] &&
            (guest_tid(guest_pid(owner), m->b) != suspended[owner].thread ||
             !surface_fits(owner, client_box(box, frame))))
            return 87;
        popup_boxes[owner] = box;
        popup_styles[owner] = frame;
        w->id = 0x10001 + 4 * window_serial + owner;
        window_serial++;
        w->thread = guest_tid(guest_pid(owner), m->b);
        w->class_size = m->a;
        w->title_size = title;
        memcpy(w->class_name, m->data, m->a);
        memcpy(w->title, m->data + m->a, title);
        m->value = w->id;
        return 0;
    }
    if (m->c & ~3u)
        return 87;
    // The anchor is a window on this desktop, even when its class or
    // title differs from the filter. Hidden popups participate in order.
    unsigned rank = 0;
    if (after) {
        while (rank < PopupListCapacity && popup_by_rank(rank)->id != after)
            rank++;
        if (rank == PopupListCapacity)
            return 1400;
        rank++;
    }
    for (; rank < PopupListCapacity; rank++) {
        DeskWindow *w = popup_by_rank(rank);
        if (!w->id)
            continue;
        if ((m->c & 1) && !label_equal(m->data, m->a, w->class_name, w->class_size))
            continue;
        if ((m->c & 2) && !label_equal(m->data + m->a, title, w->title, w->title_size))
            continue;
        m->value = w->id;
        break;
    }
    return 0;
}
// Only the broker can create WM_CLIPBOARDUPDATE. An application cannot
// post arbitrary system messages through the peer PostMessage path.
// Reserve space for all recipients before changing any queue. Suspended
// owner windows receive their messages when the modal dialog returns.
static int session_change(unsigned change, u32 time) {
    for (unsigned slot = 0; slot < clients; ++slot)
        for (unsigned hidden = 0; hidden < 2; ++hidden) {
            DeskWindow *w = (hidden ? suspended : desk) + slot;
            if (w->id && w->session_watches && w->count == PostedLimit)
                return 0;
        }
    if (!sc_session_change(change))
        return 0;
    for (unsigned slot = 0; slot < clients; ++slot)
        for (unsigned hidden = 0; hidden < 2; ++hidden) {
            DeskWindow *w = (hidden ? suspended : desk) + slot;
            if (!w->id || !w->session_watches)
                continue;
            DeskPost *p = &w->posts[(w->head + w->count) % PostedLimit];
            *p = (DeskPost){.code = 0x2b1, .time = time};
            encode(p->parameters, 8, change);
            encode(p->parameters + 8, 8, session_for_slot(slot));
            w->count++;
            if (!hidden)
                input_changes[slot] |= QsPosted;
        }
    return 1;
}
static void clipboard_post(DeskWindow *w, unsigned target, u64 now, u32 formats) {
    if (w->count == PostedLimit) {
        // Keep the last published count even if a writer reopens
        // the clipboard before the queue drains. Zero is a real count.
        w->clip_deferred = formats + 1;
        return;
    }
    DeskPost *p = &w->posts[(w->head + w->count) % PostedLimit];
    *p = (DeskPost){.code = 0x31d, .time = (now - session_start) / 1000000};
    encode(p->parameters, 8, formats);
    w->count++;
    w->clip_deferred = 0;
    if (w == desk + target)
        input_changes[target] |= QsPosted;
}
static void announce_clipboard(void) {
    if (clip.open || !clip.changed)
        return;
    clip.changed = 0;
    u64 now = monotonic();
    for (unsigned i = 0; i < clients; i++) {
        if (desk[i].id && desk[i].clip_listener)
            clipboard_post(desk + i, i, now, clip.count);
        if (suspended[i].id && suspended[i].clip_listener)
            clipboard_post(suspended + i, i, now, clip.count);
    }
}
static u32 receive_window(unsigned owner, Message *m) {
    if (sent[owner].sender && !sent[owner].issued) {
        Message *source = &channels[sent[owner].sender - 1].pending;
        sent[owner].issued = 1;
        m->a = source->a;
        m->n = source->n;
        memcpy(m->data, source->data, m->n);
        m->value = 1;
    } else if (!m->a && desk[owner].count) {
        DeskWindow *w = desk + owner;
        DeskPost *p = &w->posts[w->head];
        m->a = p->code;
        m->b = p->time;
        m->n = 16;
        memcpy(m->data, p->parameters, 16);
        m->value = 2;
        w->head = (w->head + 1) % PostedLimit;
        w->count--;
        if (w->clip_deferred)
            clipboard_post(w, owner, monotonic(), w->clip_deferred - 1);
    }
    return 0;
}
// Include hidden top-level windows in the relationship query. Absent
// slots have no HWND and must not interrupt traversal in either direction.
static unsigned snapshot_popups(u32 *windows) {
    unsigned n = 0;
    for (unsigned i = 0; i < PopupListCapacity; i++) {
        u32 id = popup_by_rank(i)->id;
        if (id)
            windows[n++] = id;
    }
    return n;
}
static u32 related_popup(u64 hwnd, Message *m) {
    u32 windows[PopupListCapacity];
    unsigned n = snapshot_popups(windows), rank = PopupListCapacity;
    for (unsigned i = 0; i < n; i++)
        if (windows[i] == hwnd)
            rank = i;
    if (hwnd == DesktopHandle) {
        if (m->a == 5 && n)
            m->value = windows[0];
        return m->a > 6 ? 87 : 0;
    }
    if (rank == PopupListCapacity)
        return 1400;
    switch (m->a) {
    case 0:
        m->value = windows[0];
        break;
    case 1:
        m->value = windows[n - 1];
        break;
    case 2:
        m->value = rank + 1 < n ? windows[rank + 1] : 0;
        break;
    case 3:
        m->value = rank ? windows[rank - 1] : 0;
        break;
    case 4: { // GW_OWNER
        unsigned slot = desk_owner(hwnd);
        if (slot < Clients)
            m->value = suspended[slot].id;
        break;
    }
    case 5:
        break;
    case 6: // GW_ENABLEDPOPUP
    case 7: // GetLastActivePopup
        // A modal window under construction has no visible popup yet.
        // GW_ENABLEDPOPUP returned NULL for the owner in that state on
        // both sides of WM_INITDIALOG. GetLastActivePopup keeps the owner.
        m->value = m->a == 7 ? hwnd : 0;
        for (unsigned i = 0; i < Clients; ++i)
            if (suspended[i].id == hwnd && desk[i].id &&
                (m->a == 7 ? (desk[i].focus & 1) : popup_shown[i] && !popup_disabled[i]))
                m->value = desk[i].id;
        break;
    default:
        return 87;
    }
    return 0;
}
static int resize_client(unsigned owner, PopupBox prior, PopupBox next) {
    if (prior.w != next.w || prior.h != next.h) {
        if (!frames || frames->views[owner][0].painting || frames->open_views[owner])
            return 0;
        if (SeparatePlanes) {
            if (!surface_fits(owner, next))
                return 0;
            repack_surface(owner, prior, next);
        }
        // Never reveal pixels left over from a former, larger extent.
        for (unsigned y = 0; y < next.h; y++) {
            unsigned start = y < prior.h ? prior.w : 0;
            if (start >= next.w)
                continue;
            memset(surface_at(frames->painted, owner, start, y), 0, 3 * (next.w - start));
            if (!headless)
                memset(surface_at(frames->visible, owner, start, y), 0, 3 * (next.w - start));
        }
        replace_region(&frames->views[owner][0].update, 0);
    }
    return 1;
}
// A synchronous sender's packet remains private in its channel until
// completion. The poll loop never reads a second request on that pipe.
static u32 desk_request(unsigned owner, Message *m, u64 now, int *defer) {
    u64 hwnd = m->value;
    unsigned n = m->n;
    m->value = m->n = 0;
    *defer = 0;
    if (m->op == AnswerWindow || m->op == ReceiveWindow || m->op == RetireWindow)
        expire_window(owner, now);
    if (m->op == SuspendOwner || m->op == RestoreOwner) {
        if (!frames || owner >= frames->owners || !SeparatePlanes || n || !hwnd ||
            m->a >= ThreadLimit || m->inherit || m->c)
            return 87;
        u32 status = m->op == SuspendOwner ? suspend_owner(owner, hwnd, m->a, m->b)
                                           : restore_owner(owner, hwnd, m->a, m->b);
        m->value = !status;
        return status;
    }
    if (m->op == ListWindows) {
        if (n || hwnd || m->a || m->b || m->c || m->inherit)
            return 87;
        u32 windows[PopupListCapacity];
        unsigned count = snapshot_popups(windows);
        for (unsigned i = 0; i < count; i++)
            encode(m->data + i * 4, 4, windows[i]);
        m->n = 4 * count;
        m->value = 1;
        return 0;
    }
    if (m->op == PublishWindow || m->op == SearchWindow) {
        // Class atom, creator version and immutable styles follow the labels.
        FrameStyle frame = {0};
        u32 stamp = 0;
        if (m->op == PublishWindow) {
            if (hwnd > 3 || n < WindowClassBytes || n > sizeof(m->data))
                return 87;
            n -= WindowClassBytes;
            stamp = decode(m->data + n, 4);
            frame = (FrameStyle){decode(m->data + n + 4, 4), decode(m->data + n + 8, 4), 0};
            if (!accepts_frame(frame))
                return 87;
            if (!(u16)stamp || (stamp >> 16) > 0x500)
                return 87;
        }
        u32 status = window_labels(owner, m, n, hwnd, frame);
        if (!status && m->op == PublishWindow) {
            desk[owner].class_stamp = stamp;
            caption_text(owner, desk[owner].title, desk[owner].title_size);
            desk[owner].saved = initial_placement(popup_boxes[owner]);
            popup_disabled[owner] = hwnd & 1u;
            desk[owner].ansi = hwnd >> 1;
            order_popup(owner, 1);
            if (SeparatePlanes)
                new_surface(owner, popup_client(owner));
        }
        return status;
    }
    if (m->op == ReadGuiThread) {
        if (n || hwnd)
            return 87;
        for (unsigned i = 0; i < Clients; i++) {
            if (!desk[i].id || (m->a ? desk[i].thread != m->a : keyboard_owner != i + 1))
                continue;
            m->value = desk[i].id;
            m->b = desk[i].focus | (capture_owner == i + 1 ? 4 : 0);
            const CaretBox *caret = &published_carets[i].logical;
            if (m->c == 1 && caret->left < caret->right) {
                pack_caret(m->data, caret);
                m->n = CaretBytes;
                m->a = published_carets[i].child ? published_carets[i].child : desk[i].id;
                m->c = caret->flags & CaretShown;
            }
            return 0;
        }
        return m->a ? 1444 : 0;
    }
    if (m->op == RelatedPopup)
        return n ? 87 : related_popup(hwnd, m);
    if (m->op == HitPopup) {
        if (n)
            return 87;
        unsigned hit = hit_popup((int)m->a, (int)m->b);
        m->value = hit < Clients                                                   ? desk[hit].id
                   : m->a < (unsigned)ScreenWidth && m->b < (unsigned)ScreenHeight ? DesktopHandle
                                                                                   : 0;
        return 0;
    }
    if (m->op == AnswerWindow) {
        if (n || !sent[owner].issued)
            return 87;
        if (sent[owner].sender)
            answer_window(owner, hwnd, 0);
        else
            sent[owner].issued = 0;
        m->value = 1;
        return 0;
    }
    unsigned target = desk_owner(hwnd);
    OwnerSurface *saved = 0;
    if (target == Clients && hwnd) {
        for (unsigned i = 0; i < Clients; i++) {
            if (suspended[i].id != hwnd)
                continue;
            // Suspended windows remain queryable. Never dispatch a
            // mutation or a peer's message into the replacement dialog.
            if (m->op != InspectPopup && m->op != ReadCaption && m->op != IdentifyWindow)
                return owner == i ? 170 : 5;
            target = i;
            saved = backgrounds + target;
            break;
        }
    }
    if (target == Clients)
        return m->op == IdentifyWindow && !m->a ? 0 : 1400;
    DeskWindow *w = (saved ? suspended : desk) + target;
    switch (m->op) {
    case WatchSession:
        if (target != owner)
            return 5;
        if (!session_for_slot(owner))
            return 50;
        if (n || m->a > 1 || m->c || m->inherit || (!m->a && (m->b || !w->session_watches)))
            return 87;
        // Both flags select this broker's sole interactive session.
        // A repeated registration ignores flags and needs its own removal.
        if (m->a) {
            if (!w->session_watches && m->b > 1)
                return 87;
            if (w->session_watches == ~0u)
                return 1816;
            w->session_watches++;
        } else
            w->session_watches--;
        m->value = 1;
        return 0;
    case PromotePopup: {
        // Only the foreground launcher can return to its own live child.
        // A real pointer press is always bound to its original recipient.
        int peer = owner != target;
        if (peer && (!workspace || !child_mode || owner || !target || !launched[target].started ||
                     keyboard_owner != 1 || m->a || buttons || capture_owner || dropped.owner))
            return 5;
        if (n || m->a > 1)
            return 87;
        if (no_foreground || !popup_shown[target] || popup_disabled[target])
            return 5;
        if (m->a) {
            // Only an actual, dequeued button press authorizes the switch.
            if (!workspace || input_wait.owner != owner + 1 || !input_wait.delivered ||
                !input_wait.press || now >= input_wait.until)
                return 5;
            input_wait.press = 0;
        } else if (!can_activate(owner))
            return 5;
        int repaint = caption_switch(target) || popup_order[0] != target;
        select_foreground(target);
        if (peer) {
            w->activate = 1;
            input_changes[target] |= QsSend;
        }
        if (popup_order[0] != target)
            order_popup(target, 1);
        if (repaint) {
            if (workspace && presented[target]) {
                // A click consumes the one-shot grant above. The worker
                // cannot call SetCapture until this synchronous foreground
                // change returns. Exclude just this broker-side frame from
                // its budget, never subsequent redraws requested by a client.
                u64 start = m->a ? monotonic() : 0;
                send_workspace();
                if (m->a)
                    input_wait.until += monotonic() - start;
            }
        }
        m->value = 1;
        return 0;
    }
    case PublishEncoding:
        if (owner != target)
            return 5;
        if (n || m->a > 1)
            return 87;
        w->ansi = m->a;
        m->value = 1;
        return 0;
    case UpdateCaret:
        return owner == target ? update_caret(owner, m, n) : 5;
    case PublishFocus: {
        unsigned before = keyboard_owner;
        if (owner != target)
            return 5;
        if (n || m->a > 3)
            return 87;
        if ((m->a & 1) && !keyboard_owner && popup_shown[target] && !popup_disabled[target])
            select_foreground(target);
        if (!(m->a & 1) && keyboard_owner == target + 1) {
            keyboard_owner = 0;
            child_foreground = 0;
        }
        w->focus = m->a;
        m->b = keyboard_owner == target + 1;
        m->value = 1;
        if (before != keyboard_owner && title_visible(target))
            send_workspace();
        return 0;
    }
    case InspectPopup: {
        FrameStyle style = saved ? saved->style : popup_styles[target];
        PopupBox outer = saved ? saved->box : popup_boxes[target];
        if (n || m->a > 2)
            return 87;
        if (m->a == 1) {
            pack_placement(m->data, w->saved);
            encode(m->data + SavedBytes, 4, w->class_stamp);
            encode(m->data + SavedBytes + 4, 4, w->focus & 1);
            encode(m->data + SavedBytes + 8, 4, style.style);
            encode(m->data + SavedBytes + 12, 4, style.extended);
            m->n = PopupInfoBytes;
        }
        PopupBox inspect = outer;
        if (m->a == 2)
            inspect = saved ? client_box(outer, style) : popup_client(target);
        m->a = pair16(inspect.x, inspect.y);
        m->b = pair16(inspect.w, inspect.h);
        m->c = (saved ? saved->state | PopupDisabled
                      : popup_state[target] | (popup_disabled[target] << 1)) |
               (style.bar ? PopupBar : 0);
        m->value = 1;
        return 0;
    }
    case SavePlacement: {
        if (owner != target)
            return 5;
        SavedPlacement updated;
        if (n != SavedBytes || !unpack_placement(m->data, &updated) ||
            !accepts_outer(owner, updated.normal_box, popup_styles[owner]))
            return 87;
        if (!(popup_state[target] & (PopupIconic | PopupZoomed)))
            updated.normal_box = popup_boxes[owner];
        w->saved = updated;
        m->value = 1;
        return 0;
    }
    case MovePopup: {
        if (owner != target)
            return 5;
        PopupBox next = popup_box(m->a, m->b);
        unsigned state = m->c & (PopupIconic | PopupZoomed);
        SavedPlacement updated = w->saved;
        if (n && (n != SavedBytes || !unpack_placement(m->data, &updated) ||
                  !accepts_outer(owner, updated.normal_box, popup_styles[owner])))
            return 87;
        if (m->c > 127 || state == (PopupIconic | PopupZoomed) ||
            (m->c & RaisePopup && m->c & LowerPopup) || (state && !SeparatePlanes) ||
            (state == PopupIconic ? !is_parked(next)
                                  : !accepts_outer(owner, next, popup_styles[owner])))
            return 87;
        PopupBox outer = next;
        PopupBox prior = popup_client(target);
        if (state != PopupIconic)
            next = client_box(outer, popup_styles[target]);
        if (!resize_client(owner, prior, next))
            return 170;
        int redraw = popup_shown[target] || (m->c & PopupVisible);
        if (!state)
            updated.normal_box = outer;
        w->saved = updated;
        popup_boxes[target] = outer;
        // An iconic window still has WS_VISIBLE but occupies no part
        // of the desktop. Never send physical input to its parked box.
        popup_state[target] = state | (m->c & PopupVisible);
        popup_shown[target] = (m->c & PopupVisible) && state != PopupIconic;
        popup_disabled[target] = !!(m->c & PopupDisabled);
        if (m->c & RaisePopup)
            order_popup(target, 1);
        if (m->c & LowerPopup)
            order_popup(target, 0);
        // SW_SHOWMINIMIZED can keep an iconic window active, whereas
        // SW_MINIMIZE relinquishes activation. Neither receives raw keys.
        int requested = (m->c & ActivatePopup) && (m->c & PopupVisible) && !popup_disabled[target];
        if (requested && (!workspace || can_activate(target)))
            select_foreground(target);
        else if (requested && (m->c & RaisePopup) && keyboard_owner &&
                 popup_shown[keyboard_owner - 1]) {
            // A rejected show-and-activate request may place the new
            // window just behind the foreground, never over its input.
            // Explicit SWP_NOACTIVATE requests keep their own Z order.
            order_popup(keyboard_owner - 1, 1);
        } else if (!popup_shown[target] || popup_disabled[target]) {
            if (keyboard_owner == target + 1) {
                keyboard_owner = 0;
                child_foreground = 0;
                // A minimized foreground window yields to the next
                // visible popup. This is a notification, not new input.
                unsigned next_owner = foreground();
                if (workspace && state == PopupIconic && next_owner < Clients &&
                    desk[next_owner].id && presented[next_owner]) {
                    select_foreground(next_owner);
                    desk[next_owner].activate = 1;
                    input_changes[next_owner] |= QsSend;
                }
            }
        }
        if (workspace && redraw && presented[target])
            send_workspace();
        m->value = 1;
        return 0;
    }
    case IdentifyWindow:
        m->value = w->thread;
        m->c = w->ansi;
        m->b = guest_pid(target);
        return 0;
    case ReadCaption:
        if (m->a > 1)
            return 87;
        m->n = m->a ? w->class_size : w->title_size;
        memcpy(m->data, m->a ? w->class_name : w->title, m->n);
        m->value = 1;
        return 0;
    case SetMenuPanel: {
        if (owner != target)
            return 5;
        int context = m->a == ContextPanel;
        if (n > sizeof m->data || (!m->a && (n || m->b || m->c)) ||
            (!context && m->a > window_bars[owner].count))
            return 87;
        if (m->a) {
            if (!workspace || !font_data || !popup_shown[owner] ||
                (!context && !popup_styles[owner].bar) || popup_disabled[owner] ||
                keyboard_owner != owner + 1 || capture_owner != owner + 1 ||
                (shown_menu.owner == owner + 1))
                return 5;
            MenuPath checked = {0};
            if (!unpack_path(&checked, window_bars + owner, popup_client(owner), m->a, m->b, m->c,
                             m->data, n))
                return 87;
            dropped.owner = owner + 1;
            dropped.index = m->a;
            dropped.path.count = checked.count;
            for (unsigned j = 0; j < checked.count; j++)
                dropped.path.panes[j] = checked.panes[j];
        } else if (dropped.owner == owner + 1)
            dropped.owner = 0;
        if (workspace && popup_shown[owner] && presented[owner])
            send_workspace();
        m->value = 1;
        return 0;
    }
    case SetWindowBar: {
        if (owner != target)
            return 5;
        if (m->a > 1 || m->b || m->c || (!m->a && n))
            return 87;
        if (workspace && m->a && !font_data)
            return 50;
        FrameStyle frame = popup_styles[target];
        frame.bar = m->a;
        if (!accepts_outer(target, w->saved.normal_box, frame) ||
            (!(popup_state[target] & PopupIconic) &&
             !accepts_outer(target, popup_boxes[target], frame)))
            return 87;
        MenuLabels bar = {0};
        if (m->a && !unpack_labels(&bar, m->data, n))
            return 87;
        if (!(popup_state[target] & PopupIconic) &&
            !resize_client(target, popup_client(target), client_box(popup_boxes[target], frame)))
            return 170;
        popup_styles[target] = frame;
        window_bars[target] = bar;
        if (dropped.owner == owner + 1)
            dropped.owner = 0;
        if (workspace && popup_shown[target] && presented[target])
            send_workspace();
        m->value = 1;
        return 0;
    }
    case SetWindowMenu: {
        if (owner != target)
            return 5;
        if (n || m->c > 1 || m->a & ~0x77f7fu || (!m->c && (m->b || (m->a >> 16))))
            return 87;
        unsigned mask = m->a & MenuMask, disabled = m->a >> 8 & MenuMask, sel = m->a >> 16;
        if ((disabled & ~mask) || (sel && (!(mask & (1u << (sel - 1))) || sel == DividerRow + 1)))
            return 87;
        if (m->c) {
            if (!workspace || !font_data || !title_visible(owner) || !mask ||
                dropped.owner == owner + 1 || !(popup_styles[owner].style & SystemMenu) ||
                popup_disabled[owner] || keyboard_owner != owner + 1 || capture_owner != owner + 1)
                return 5;
            PopupBox bounds = menu_bounds(mask, (short)m->b, (short)(m->b >> 16));
            shown_menu.panel = (MenuPanel){bounds, mask, disabled, sel};
            shown_menu.owner = owner + 1;
        } else if (shown_menu.owner == owner + 1)
            shown_menu.owner = 0;
        close_dimmed[owner] = !((mask & ~disabled) & (1u << CloseRow));
        if (title_visible(owner))
            send_workspace();
        m->value = 1;
        return 0;
    }
    case RenameWindow:
        if (owner != target)
            return 5;
        if (n % 2 || n > WindowLabelBytes)
            return 87;
        memcpy(w->title, m->data, n);
        w->title_size = n;
        caption_text(owner, w->title, n);
        if (title_visible(owner))
            send_workspace();
        m->value = 1;
        return 0;
    case RetireWindow:
        if (owner != target)
            return 5;
        retire_window(owner, 0);
        m->value = 1;
        return 0;
    case ReceiveWindow:
        if (owner != target)
            return 5;
        if (n || m->a > 1)
            return 87;
        return receive_window(owner, m);
    case PostWindow:
    case SendWindow:
        if (owner == target || m->inherit || m->b > 2 || (m->op == PostWindow && m->b) ||
            (!m->b && m->c) || m->c > 5000)
            return 87;
        if (m->a == CopyWindowData) {
            if (m->op == PostWindow)
                return 1159;
            if (n < 16 || n > 16 + WindowPayload)
                return 87;
            u64 sender = decode(m->data, 8);
            if (sender && sender != desk[owner].id)
                return 1400;
        } else {
            if (m->op == PostWindow && (m->a == 12 || m->a == 13)) // WM_SETTEXT/WM_GETTEXT
                return 1159;
            int app = m->a >= 0x8000 && m->a <= 0xbfff;
            if (n != 16 || (!app && m->a && !(m->op == PostWindow && scalar_post(m->a))))
                return 50;
        }
        if (m->op == PostWindow) {
            if (w->count == PostedLimit)
                return 1816;
            DeskPost *p = &w->posts[(w->head + w->count) % PostedLimit];
            w->count++;
            input_changes[target] |= QsPosted;
            p->code = m->a;
            p->time = (now - session_start) / 1000000;
            memcpy(p->parameters, m->data, 16);
            m->value = 1;
            return 0;
        }
        expire_window(target, now);
        if (m->b && !m->c)
            return 1460;
        if (sent[target].sender || sent[target].issued || sent[owner].sender)
            return 1131;
        input_changes[target] |= QsSend;
        sent[target].sender = owner + 1;
        sent[target].timed = m->b;
        sent[target].deadline = now + (m->b ? m->c * 1000000ul : 5000000000ul);
        m->n = n;
        *defer = 1;
        return 0;
    default:
        return 87;
    }
}
