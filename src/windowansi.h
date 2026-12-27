// All currently registered window procedures are Unicode. ANSI callers
// see Windows-31J bytes, including the output count and buffer bound.
enum { WindowTextLimit = 4096 };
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
static u64 read_ansi_window(u64 hwnd, u64 out, int capacity, int name) {
    // WM_GETTEXT can run arbitrary guest callbacks. Pass only a bounded
    // scratch address on the calling guest thread's stack.
    if (capacity > WindowTextLimit)
        return error(122);
    if (capacity <= 0)
        return name ? error(122) : 0;
    if (!out)
        return error(87);
    u64 *sp = reg + (arm ? 31 : 4), top = *sp, bytes = 2u * capacity;
    if (top < STACK_AT(running) + bytes + 1024 || top > STACK_AT(running) + StackSize)
        return error(1001);
    u64 buffer = *sp = (top - bytes) & ~15ul;
    u8 *wide = access_at(buffer, bytes, W | R);
    memset(wide, 0, bytes);
    u64 copied = query_label(name ? ApiGetClassNameW : ApiGetWindowTextW,
                             (u64[]){hwnd, buffer, (u32)capacity});
    u64 result = 0;
    if (copied >= (u32)capacity)
        error(13);
    else {
        u8 converted[WindowTextLimit];
        result = encode_window_label(wide, copied, converted, capacity);
        memcpy(access_at(out, result + 1, W), converted, result + 1);
    }
    *sp = top;
    return result;
}
static u64 set_ansi_window(GuestWindow *w, u64 input) {
    if (!w || w->owner != running)
        return error(50);
    if (!input)
        return call_target(w, WmSetText, 0, 0);
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    u8 text[WindowTextLimit * 2];
    unsigned n;
    if (!guest_text(&input, 0, text, sizeof(text) - 2, &n))
        return 0;
    if (top < STACK_AT(running) + n + 1026 || top > STACK_AT(running) + StackSize)
        return error(1001);
    encode(text + n, 2, 0);
    u64 buffer = *sp = (top - n - 2) & ~15ul;
    memcpy(access_at(buffer, n + 2, W), text, n + 2);
    u64 result = call_target(w, WmSetText, 0, buffer);
    *sp = top;
    return result;
}
// Unicode WNDPROCs report UTF-16 units. A Windows-31J caller may need
// two bytes per unit. Do not request the text just to count it, since
// the application can observe or override WM_GETTEXT separately.
static u64 ansi_text_capacity(u64 hwnd) {
    u64 units = query_label(ApiGetWindowTextLengthW, (u64[]){hwnd});
    if (units > 0x3ffffffful)
        return error(534);
    return units * 2;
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
        return read_ansi_window(hwnd, a[1], a[2], 1);
    if (id == ApiGetWindowTextLengthA)
        return ansi_text_capacity(hwnd);
    if (id == ApiGetWindowTextA || id == ApiGetDlgItemTextA)
        return read_ansi_window(hwnd, a[1], a[2], 0);
    if (id == ApiSetWindowTextA || id == ApiSetDlgItemTextA)
        return set_ansi_window(w, a[1]);
    // SendMessageA and SendDlgItemMessageA. Leave unknown system
    // messages out until their pointer and character semantics are known.
    if (!w || w->owner != running)
        return error(50);
    u32 m = a[1];
    if (m == WmGetText)
        return read_ansi_window(hwnd, a[3], a[2], 0);
    if (m == WmSetText)
        return set_ansi_window(w, a[3]);
    if (m == WmTextLength)
        return ansi_text_capacity(hwnd);
    if (m == WmCommand || m == WmClose || m == 0 || (m >= BmGetCheck && m <= BmClick) || m >= 0x400)
        return call_target(w, m, a[2], a[3]);
    return error(50);
}
