// This GUI queue owns at most one top-level window. Keep the logical
// position even while hidden. The broker only receives validated boxes.
typedef struct {
    u64 hwnd;
    int x, y, width, height;
    unsigned hidden, gray, control;
} QueueCaret;
static QueueCaret queue_caret;
// Clip in each ancestor's coordinates before translating the next
// origin. The broker handles the root's visibility and client boundary,
// including later root moves that require no new child request.
static ClientRect project_caret(GuestWindow *target, ClientRect box) {
    while (target->parent) {
        if (!target->shown || !intersect_client(&box, 0, 0, target->box.w, target->box.h))
            return (ClientRect){0};
        box.left += target->box.x;
        box.right += target->box.x;
        box.top += target->box.y;
        box.bottom += target->box.y;
        target = local_window(target->parent);
        if (!target)
            fail("missing caret ancestor", 0);
    }
    return box;
}
static int publish_caret(QueueCaret next) {
    Message m = {.op = UpdateCaret, .value = window.hwnd};
    if (next.hwnd) {
        long right = (long)next.x + next.width, bottom = (long)next.y + next.height;
        if (right > 0x7fffffff || bottom > 0x7fffffff)
            return error(87);
        m.a = (next.hidden ? 0 : CaretShown) | (next.gray ? CaretGray : 0);
        m.n = CaretBytes;
        encode(m.data, 4, next.x);
        encode(m.data + 4, 4, next.y);
        encode(m.data + 8, 4, right);
        encode(m.data + 12, 4, bottom);
        if (next.hwnd != window.hwnd) {
            GuestWindow *child = child_by_id(next.hwnd);
            if (!child)
                return error(1400);
            ClientRect local = {next.x, next.y, right, bottom};
            // EDIT paints its own colored stroke. Publish the logical
            // rectangle to readers without applying a second XOR mask.
            ClientRect area = next.control ? (ClientRect){0} : project_caret(child, local);
            m.n += CaretBytes;
            m.b = next.hwnd;
            encode(m.data + 16, 4, area.left);
            encode(m.data + 20, 4, area.top);
            encode(m.data + 24, 4, area.right);
            encode(m.data + 28, 4, area.bottom);
        }
    }
    if (!rpc(&m))
        return 0;
    queue_caret = next;
    if (next.hwnd) {
        queues[running].caret_x = next.x;
        queues[running].caret_y = next.y;
    }
    return 1;
}
static void sync_edit_caret(GuestWindow *c, int claim);
static void refresh_child_caret(GuestWindow *w) {
    if (queue_caret.control) {
        if (queue_caret.hwnd == w->hwnd)
            sync_edit_caret(w, 0);
        return;
    }
    u64 target = queue_caret.hwnd;
    if ((target == w->hwnd || child_of(w->hwnd, target)) && !publish_caret(queue_caret))
        fail("cannot relocate child caret", target);
}
static void retire_child_caret(const GuestWindow *w) {
    if (queue_caret.hwnd == w->hwnd && !publish_caret((QueueCaret){0}))
        fail("cannot detach child caret", w->hwnd);
}
static int apply_user_caret(QueueCaret next) {
    QueueCaret old = queue_caret;
    if (!publish_caret(next))
        return 0;
    if (old.control) {
        GuestWindow *w = child_by_id(old.hwnd);
        if (w && !w->destroying)
            expose_window(w);
    }
    return 1;
}
static u32 caret_api(unsigned id, const u64 *a) {
    // The virtual desktop uses the non-blinking accessibility setting.
    // No timer or idle wakeup is needed to keep a steady caret visible.
    if (id == ApiGetCaretBlinkTime)
        return ~0u;
    MessageQueue *q = queues + running;
    if (id == ApiGetCaretPos) {
        if (!a[0])
            return error(87);
        u8 *point = access_at(a[0], 8, W);
        encode(point, 4, q->caret_x);
        encode(point + 4, 4, q->caret_y);
        return 1;
    }
    if (id == ApiCreateCaret) {
        GuestWindow *w = local_window(a[0]);
        if (!w)
            return error(1400);
        if (running != w->owner)
            return error(5);
        if (a[1] > 1 || (desktop && !workspace))
            return error(50);
        int width = a[2], height = a[3];
        if (width < 0 || height < 0)
            return error(87);
        if (!width)
            width = system_metric(5, 96);
        if (!height)
            height = system_metric(6, 96);
        return apply_user_caret(
            (QueueCaret){w->hwnd, q->caret_x, q->caret_y, width, height, 1, !!a[1], 0});
    }
    QueueCaret next = queue_caret;
    if (!next.hwnd || window.owner != running || !local_window(next.hwnd))
        return error(5);
    switch (id) {
    case ApiSetCaretPos:
        if (next.x == (int)a[0] && next.y == (int)a[1])
            return 1;
        next.x = a[0];
        next.y = a[1];
        return apply_user_caret(next);
    case ApiDestroyCaret:
        return apply_user_caret((QueueCaret){0});
    case ApiShowCaret:
    case ApiHideCaret: {
        if (a[0] && a[0] != next.hwnd)
            return error(5);
        if (id == ApiHideCaret) {
            if (next.hidden == ~0u)
                return error(534);
            next.hidden++;
        } else if (next.hidden)
            next.hidden--;
        if (!next.hidden != !queue_caret.hidden)
            return apply_user_caret(next);
        queue_caret = next;
        // A balanced ShowCaret consumes one outstanding hide even
        // when additional hides still prevent the caret from appearing.
        return 1;
    }
    default:
        fail("unsupported caret operation", id);
    }
}
