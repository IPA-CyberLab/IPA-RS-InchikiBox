// An ANSI caller sees Windows-31J bytes. For a Unicode window only,
// translate text, the output count and the buffer bound.
enum { WindowTextLimit = 4096 };
enum { ReadCaptionText, ReadClassText, MeasureCaptionText };
static unsigned encode_window_label(const u8 *text, unsigned units, u8 *dest, unsigned size) {
    if (!size)
        return 0;
    unsigned pos = 0, out = 0;
    while (pos < units && decode(text + 2 * pos, 2)) {
        unsigned used;
        u32 cp = decode_utf16(text + 2 * pos, units - pos, &used);
        u8 bytes[2];
        unsigned count = encode_sjis(cp, bytes);
        if (!count) {
            bytes[0] = '?';
            count = 1;
        }
        if (count >= size - out)
            break;
        for (unsigned i = 0; i < count; i++)
            dest[out++] = bytes[i];
        pos += used;
    }
    dest[out] = 0;
    return out;
}
static u64 read_ansi_window(u64 hwnd, u64 out, int capacity, int op, u64 proc) {
    // WM_GETTEXT can run arbitrary guest callbacks. Pass only a bounded
    // scratch address on the calling guest thread's stack.
    if (capacity > WindowTextLimit)
        return error(122);
    if (capacity <= 0)
        return 0;
    if (!out && op != MeasureCaptionText)
        return error(87);
    if (op == ReadClassText && capacity == 1 && local_window(hwnd)) {
        save(out, 1, 0);
        return 0;
    }
    u64 *sp = reg + (arm ? 31 : 4), top = *sp, bytes = 2u * capacity;
    if (top < STACK_AT(running) + bytes + 1024 || top > stack_top(running))
        return error(1001);
    u64 buffer = *sp = (top - bytes) & ~15ul;
    u8 *wide = access_at(buffer, bytes, W | R);
    memset(wide, 0, bytes);
    u64 copied = proc ? invoke_procedure(local_window(hwnd), proc, WmGetText, capacity, buffer)
                      : query_label(op == ReadClassText ? ApiGetClassNameW : ApiGetWindowTextW,
                                    (u64[]){hwnd, buffer, (u32)capacity});
    u64 result = 0;
    if (copied >= (u32)capacity)
        error(13);
    else if (op == MeasureCaptionText)
        result = ansi_bytes(wide, 2 * copied, 0);
    else {
        u8 converted[WindowTextLimit];
        result = encode_window_label(wide, copied, converted, capacity);
        memcpy(access_at(out, result + 1, W), converted, result + 1);
    }
    *sp = top;
    return result;
}
static u64 set_ansi_window(GuestWindow *w, u64 input, u64 proc) {
    if (!w || w->owner != running)
        return error(50);
    if (!input)
        return invoke_procedure(w, proc, WmSetText, 0, 0);
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    u8 text[WindowTextLimit * 2];
    unsigned n;
    if (!guest_text(&input, 0, text, sizeof(text) - 2, &n))
        return 0;
    if (top < STACK_AT(running) + n + 1026 || top > stack_top(running))
        return error(1001);
    encode(text + n, 2, 0);
    u64 buffer = *sp = (top - n - 2) & ~15ul;
    memcpy(access_at(buffer, n + 2, W), text, n + 2);
    u64 result = invoke_procedure(w, proc, WmSetText, 0, buffer);
    *sp = top;
    return result;
}
// The Unicode subclass observes WM_GETTEXTLENGTH followed by WM_GETTEXT
// with room for the reported number of UTF-16 units and a terminator.
// Count bytes after the second callback, since its text may have changed.
static u64 ansi_text_capacity(u64 hwnd, u64 proc) {
    u64 units = proc ? invoke_procedure(local_window(hwnd), proc, WmTextLength, 0, 0)
                     : query_label(ApiGetWindowTextLengthW, (u64[]){hwnd});
    if (!units)
        return 0;
    if (units >= WindowTextLimit)
        return error(122);
    return read_ansi_window(hwnd, 0, units + 1, MeasureCaptionText, proc);
}
static u64 window_ansi(unsigned id, const u64 *a) {
    u64 hwnd = a[0];
    int item = id == ApiGetDlgItemTextA || id == ApiSetDlgItemTextA || id == ApiSendDlgItemMessageA;
    GuestWindow *w = local_window(hwnd);
    if (item) {
        if (!w || w->owner != running)
            return error(1400);
        w = child_control(hwnd, a[1]);
        if (!w) {
            if (id == ApiGetDlgItemTextA && a[2] && (int)a[3] > 0)
                save(a[2], 1, 0);
            return error(1421);
        }
        hwnd = w->hwnd;
        a++;
    }
    if (id == ApiGetClassNameA || id == ApiRealGetWindowClassA)
        return read_ansi_window(hwnd, a[1], a[2], ReadClassText, 0);
    if (w && w->ansi && w->owner == running) {
        if (id == ApiGetWindowTextLengthA)
            return raw_target(w, WmTextLength, 0, 0);
        if (id == ApiGetWindowTextA || id == ApiGetDlgItemTextA)
            return (int)a[2] > 0 ? raw_target(w, WmGetText, (u32)a[2], a[1]) : 0;
        if (id == ApiSetWindowTextA || id == ApiSetDlgItemTextA)
            return raw_target(w, WmSetText, 0, a[1]);
        return raw_target(w, a[1], a[2], a[3]);
    }
    if (id == ApiGetWindowTextLengthA)
        return ansi_text_capacity(hwnd, 0);
    if (id == ApiGetWindowTextA || id == ApiGetDlgItemTextA)
        return read_ansi_window(hwnd, a[1], a[2], ReadCaptionText, 0);
    if (id == ApiSetWindowTextA || id == ApiSetDlgItemTextA)
        return set_ansi_window(w, a[1], w ? w->proc : 0);
    if (!w && id == ApiSendMessageA && ((u32)a[1] == CopyWindowData || (u32)a[1] >= 0x400))
        return send_window(a, 0);
    // SendMessageA and SendDlgItemMessageA. Leave unknown system
    // messages out until their pointer and character semantics are known.
    if (!w || w->owner != running)
        return error(50);
    u32 m = a[1];
    if (m == WmGetText)
        return read_ansi_window(hwnd, a[3], a[2], ReadCaptionText, 0);
    if (m == WmSetText)
        return set_ansi_window(w, a[3], w ? w->proc : 0);
    if (m == WmTextLength)
        return ansi_text_capacity(hwnd, 0);
    if (m == ImeCharacter || character_message(m))
        return to_wide_proc(w, w->proc, m, a[2], a[3], CharSend);
    // EM_LINESCROLL carries two signed counts and no character buffer.
    if (m == EmLineScroll && w->klass && w->klass->kind == EditClass)
        return call_target(w, m, a[2], a[3]);
    if (m == WmSetFont || m == WmGetFont || m == CopyWindowData || m == WmCommand || m == WmClose ||
        m == 0 || (m >= BmGetCheck && m <= BmClick) || m >= 0x400)
        return call_target(w, m, a[2], a[3]);
    return error(50);
}
