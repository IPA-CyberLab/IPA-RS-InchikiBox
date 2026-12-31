// Class storage and broker labels use Unicode. Keep every translated
// pointer in the calling guest's stack until the nested procedure returns.
static u64 scratch_below(u64 top, unsigned length) {
    u64 low = STACK_AT(running);
    if (top < low + length + 1024 || top > low + stack_bytes(running))
        return error(1001);
    return (top - length) & ~15ul;
}
static int widen_label(u64 input, u64 address, u64 *result, int atom) {
    *result = input;
    if (!input || (atom && input <= 65535))
        return 1;
    u8 text[128];
    unsigned n;
    if (!guest_text(&input, 0, text, sizeof text - 2, &n))
        return 0;
    encode(text + n, 2, 0);
    memcpy(access_at(address, n + 2, W), text, n + 2);
    *result = address;
    return 1;
}
// In CREATESTRUCT the title and class fields contain separate pointers.
// Never reinterpret the data behind lpCreateParams or an integer atom.
static int creation_strings(u64 from, u64 to, int narrow) {
    u8 raw[80];
    memcpy(raw, access_at(from, 80, R), 80);
    for (unsigned i = 0; i < 2; i++) {
        u8 *field = raw + 56 + 8 * i;
        u64 p = decode(field, 8);
        if (!p || (i && p <= 65535))
            continue;
        u64 dst = to + 80 + 128 * i;
        if (narrow) {
            u8 bytes[128];
            unsigned n;
            if (!guest_text(&p, 1, bytes, sizeof bytes - 2, &n))
                return 0;
            encode_window_label(bytes, n / 2, access_at(dst, 128, W), 128);
        } else if (!widen_label(p, dst, &dst, i))
            return 0;
        encode(field, 8, dst);
    }
    memcpy(access_at(to, 80, W), raw, sizeof raw);
    return 1;
}
// Dispatch calls whose input is UTF-16 to a RegisterClassA procedure.
// Calls from ANSI entry points that already have bytes bypass this bridge.
static u64 to_ansi_proc(GuestWindow *w, u64 proc, u32 msg, u64 wp, u64 lp) {
    u64 *sp = reg + (arm ? 31 : 4), top = *sp, temp;
    if (msg == WmGetText || msg == WmTextLength) {
        // A Unicode length request runs a separate read, with the
        // reported byte count plus a terminator. For a real read, allow
        // two bytes per UTF-16 word and cap the translated result.
        int length = msg == WmTextLength;
        unsigned limit = wp;
        unsigned capacity;
        if (length) {
            u64 handle = w->hwnd;
            u64 bytes = invoke_procedure(w, proc, msg, wp, lp);
            if (!bytes || w->hwnd != handle)
                return 0;
            if (bytes >= WindowTextLimit)
                return error(122);
            capacity = bytes + 1;
            limit = bytes;
        } else {
            if (!limit || !lp)
                return invoke_procedure(w, proc, msg, wp, lp);
            if (limit > WindowTextLimit)
                return error(122);
            capacity = limit * 2;
        }
        temp = scratch_below(top, capacity);
        if (!temp)
            return 0;
        u8 *raw = access_at(temp, capacity, R | W);
        memset(raw, 0, capacity);
        *sp = temp;
        u64 count = invoke_procedure(w, proc, WmGetText, capacity, temp);
        *sp = top;
        if (count >= capacity)
            return error(13);
        u8 decoded[WindowTextLimit * 2];
        unsigned n = 0;
        for (unsigned i = 0; i < count && raw[i];) {
            unsigned used;
            u32 c = decode_sjis(raw + i, count - i, &used);
            if (c > 0xffff)
                return error(1113);
            if (n < limit)
                encode(decoded + 2 * n, 2, c);
            n++;
            i += used;
        }
        if (!length) {
            // A short Unicode buffer can receive a prefix without a
            // terminator. The result counts all translated units.
            unsigned words = n < limit ? n : limit;
            if (n < limit)
                encode(decoded + 2 * words++, 2, 0);
            memcpy(access_at(lp, 2 * words, W), decoded, 2 * words);
        }
        return n;
    }
    if ((msg == WmNcCreate || msg == WmCreate) && lp) {
        temp = scratch_below(top, 336);
        if (!temp || !creation_strings(lp, temp, 1))
            return 0;
    } else if (msg == WmSetText && lp) {
        u8 text[WindowTextLimit * 2];
        unsigned n;
        if (!guest_text(&lp, 1, text, sizeof text - 2, &n))
            return 0;
        temp = scratch_below(top, n + 1);
        if (!temp)
            return 0;
        encode_window_label(text, n / 2, access_at(temp, n + 1, W), n + 1);
    } else if (msg == ImeCharacter) {
        if (!packed_ime_character(&wp))
            return 0;
        return invoke_procedure(w, proc, msg, wp, lp);
    } else if (character_message(msg)) {
        u8 bytes[2];
        unsigned n = encode_sjis((u16)wp, bytes);
        if (!n)
            return error(1113);
        u64 h = w->hwnd;
        if (n == 2) {
            invoke_procedure(w, proc, msg, bytes[0], lp);
            if (w->hwnd != h)
                return 0;
        }
        return invoke_procedure(w, proc, msg, bytes[n - 1], lp);
    } else
        return invoke_procedure(w, proc, msg, wp, lp);
    *sp = temp;
    u64 result = invoke_procedure(w, proc, msg, wp, temp);
    *sp = top;
    return result;
}
static u64 to_wide_proc(GuestWindow *w, u64 proc, u32 msg, u64 wp, u64 lp, unsigned path) {
    if (msg == WmSetText)
        return set_ansi_window(w, lp, proc);
    if (msg == WmGetText)
        return read_ansi_window(w->hwnd, lp, wp, ReadCaptionText, proc);
    if (msg == WmTextLength)
        return ansi_text_capacity(w->hwnd, proc);
    if ((msg == WmNcCreate || msg == WmCreate) && lp) {
        u64 *sp = reg + (arm ? 31 : 4), top = *sp;
        u64 p = scratch_below(top, 336);
        if (!p || !creation_strings(lp, p, 0))
            return 0;
        *sp = p;
        u64 result = invoke_procedure(w, proc, msg, wp, p);
        *sp = top;
        return result;
    }
    if (ansi_character(path, w->hwnd, proc, msg, &wp) != CharComplete)
        return 0;
    return invoke_procedure(w, proc, msg, wp, lp);
}
static u64 call_previous(const u64 *a, unsigned ansi) {
    WindowProcedure target;
    if (!resolve_procedure(a[0], ansi, &target))
        return 0;
    int system = control_procedure(target.address);
    if (!system && target.ansi == ansi)
        return call_guest4(target.address, a[1], (u32)a[2], a[3], a[4]);
    GuestWindow *w = local_window(a[1]);
    if (!w || w->owner != running || (system && w->klass->proc != target.address))
        return error(87);
    if (target.ansi == ansi)
        return invoke_procedure(w, target.address, a[2], a[3], a[4]);
    if (target.ansi)
        return to_ansi_proc(w, target.address, a[2], a[3], a[4]);
    return to_wide_proc(w, target.address, a[2], a[3], a[4], CharPrevious);
}
static u64 default_ansi(const u64 *a) {
    GuestWindow *w = local_window(a[0]);
    if (!w || w->owner != running)
        return error(1400);
    unsigned msg = a[1];
    if (msg == ImeCharacter) {
        u64 code = a[2];
        if (ansi_character(CharDispatch, w->hwnd, w->proc, msg, &code) != CharComplete)
            return 0;
        return window_api(ApiDefWindowProcW, (u64[]){a[0], msg, code, a[3]});
    }
    if (msg == WmGetText || msg == WmTextLength) {
        unsigned units = 0;
        while (units < 63 && w->title[units])
            units++;
        u8 converted[128];
        int capacity = msg == WmGetText ? (int)a[2] : 128;
        if (capacity <= 0)
            return 0;
        unsigned n =
            encode_window_label((u8 *)w->title, units, converted, capacity > 128 ? 128 : capacity);
        if (msg == WmGetText) {
            if (!a[3])
                return error(87);
            memcpy(access_at(a[3], n + 1, W), converted, n + 1);
        }
        return n;
    }
    if (!a[3] || (msg != WmSetText && msg != WmNcCreate))
        return window_api(ApiDefWindowProcW, a);
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    u64 p = scratch_below(top, 336);
    if (!p)
        return 0;
    if (msg == WmNcCreate) {
        if (!creation_strings(a[3], p, 0))
            return 0;
    } else if (!widen_label(a[3], p, &p, 0))
        return 0;
    *sp = p;
    u64 result = window_api(ApiDefWindowProcW, (u64[]){a[0], msg, a[2], p});
    *sp = top;
    return result;
}
static u64 class_ansi(unsigned id, const u64 *a) {
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    u64 p = scratch_below(top, 336), name, title;
    if (!p)
        return 0;
    switch (id) {
    case ApiRegisterClassA:
    case ApiRegisterClassExA: {
        int extended = id == ApiRegisterClassExA;
        if (!a[0])
            return error(87);
        unsigned n = extended ? 80 : 72;
        u8 raw[80];
        memcpy(raw, access_at(a[0], n, R), n);
        if (extended && decode(raw, 4) != 80)
            return error(87);
        if (decode(raw + 56, 8) > 65535)
            return error(50);
        if (!widen_label(decode(raw + 64, 8), p + 80, &name, 1))
            return 0;
        encode(raw + 64, 8, name);
        memcpy(access_at(p, n, W), raw, n);
        return register_class(p, extended, 1);
    }
    case ApiUnregisterClassA:
        return widen_label(a[0], p, &name, 1) ? unregister_class(name, a[1]) : 0;
    case ApiGetClassInfoA:
    case ApiGetClassInfoExA: {
        if (!widen_label(a[1], p, &name, 1))
            return 0;
        WindowClass *c = find_class(name, a[0]);
        if (c && c->menu > 65535)
            return error(50);
        u64 result = class_info((u64[]){a[0], name, a[2]}, id == ApiGetClassInfoExA, 1);
        if (result)
            save(a[2] + 64, 8, a[1]);
        return result;
    }
    case ApiFindWindowA:
    case ApiFindWindowExA: {
        int ex = id == ApiFindWindowExA;
        if (!widen_label(a[ex ? 2 : 0], p, &name, 1) ||
            !widen_label(a[ex ? 3 : 1], p + 128, &title, 0))
            return 0;
        return ex ? find_child_window((u64[]){a[0], a[1], name, title})
                  : find_window(0, name, title);
    }
    case ApiCreateWindowExA: {
        u64 converted[12];
        memcpy(converted, a, sizeof converted);
        if (!widen_label(a[1], p, &converted[1], 1) ||
            !widen_label(a[2], p + 128, &converted[2], 0))
            return 0;
        *sp = p;
        u64 result = window_api(ApiCreateWindowExW, converted);
        *sp = top;
        return result;
    }
    }
    return error(50);
}
// Both entry points share the same byte offsets and size checks.
// Only procedures and pointer-valued menu names need conversion.
static u64 property_ansi(unsigned id, const u64 *a) {
    GuestWindow *w = local_window(a[0]);
    if (!w)
        return error(1400);
    switch (id) {
    case ApiGetClassLongPtrW:
    case ApiSetClassLongPtrW:
    case ApiGetClassLongW:
    case ApiSetClassLongW:
        if ((int)a[1] == -8 && w->klass->menu > 65535)
            return error(50);
        return class_property(w->klass, id, a, 1);
    default:
        return window_property(w, id, a, 1);
    }
}
