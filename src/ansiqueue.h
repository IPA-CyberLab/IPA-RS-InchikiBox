// A stored MSG uses UTF-16. Narrow readers can take two bytes for one
// character. In the opposite direction, an unfinished byte pair belongs
// to the thread, delivery path and destination that received the lead.
enum { WmSysChar = 0x106, ImeCharacter = 0x286 };
// Unlike WM_CHAR, the ANSI WM_IME_CHAR carries the lead byte and
// trail byte together in one word. Neither consumes a pending lead.
static int packed_ime_character(u64 *wp) {
    u8 pair[2];
    unsigned n = *wp > 0xffff ? 0 : encode_sjis(*wp, pair);
    if (!n)
        return error(1113);
    *wp = n == 1 ? pair[0] : (pair[0] << 8) | pair[1];
    return 1;
}
enum { CharSend, CharPost, CharThreadPost, CharDispatch, CharPrevious, CharPathCount };
typedef struct {
    u64 hwnd, proc;
    u32 msg;
    u8 first;
} PartialCharacter;
static PartialCharacter partial_chars[ThreadLimit][CharPathCount];
static int character_message(u32 msg) {
    return msg == 0x102 || msg == 0x103 || msg == WmSysChar || msg == 0x107;
}
enum { CharError = -1, CharPending, CharComplete };
static int ansi_character(unsigned path, u64 hwnd, u64 proc, u32 msg, u64 *wp) {
    if (msg == ImeCharacter) {
        u8 bytes[2] = {*wp > 255 ? *wp >> 8 : *wp, *wp};
        unsigned used, n = *wp > 255 ? 2 : 1;
        u32 code = decode_sjis(bytes, n, &used);
        if (*wp > 0xffff || used != n || code > 0xffff) {
            error(1113);
            return CharError;
        }
        *wp = code;
        return CharComplete;
    }
    if (!character_message(msg))
        return CharComplete;
    PartialCharacter *state = &partial_chars[running][path];
    u8 pair[2] = {*wp, 0};
    unsigned n = 1, used;
    if (*wp > 255) {
        state->first = 0;
        error(50);
        return CharError;
    }
    if (state->first) {
        if (state->hwnd != hwnd || state->proc != proc || state->msg != msg) {
            // Never join bytes sent to different windows or procedures.
            state->first = 0;
            error(1113);
            return CharError;
        }
        pair[1] = pair[0];
        pair[0] = state->first;
        state->first = 0;
        n = 2;
    } else if ((*wp >= 0x81 && *wp <= 0x9f) || (*wp >= 0xe0 && *wp <= 0xfc)) {
        *state = (PartialCharacter){hwnd, proc, msg, *wp};
        return CharPending;
    }
    u32 cp = decode_sjis(pair, n, &used);
    if (cp > 0xffff || used != n) {
        error(1113);
        return CharError;
    }
    *wp = cp;
    return CharComplete;
}
static void cancel_partial_chars(u64 hwnd) {
    for (unsigned t = 0; t < ThreadLimit; t++)
        for (unsigned p = 0; p < CharPathCount; p++)
            if (p != CharThreadPost && partial_chars[t][p].hwnd == hwnd)
                partial_chars[t][p].first = 0;
}
// Inspect a character without changing the stored MSG. Commit the next
// byte only after a successful PM_REMOVE copy to the guest.
static int inspect_character(int ansi, u64 *wp, u32 *trail) {
    if (*trail) {
        if (!ansi)
            return error(1113);
        *wp = *trail;
        *trail = 0;
    } else if (ansi) {
        u8 bytes[2];
        unsigned n = *wp > 0xffff ? 0 : encode_sjis(*wp, bytes);
        if (!n)
            return error(1113);
        *wp = bytes[0];
        *trail = n == 2 ? bytes[1] : 0;
    }
    return 1;
}
