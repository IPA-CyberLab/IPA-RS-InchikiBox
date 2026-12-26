#include "kana.h"
enum {
    ImeStart = 0x10d,
    ImeEnd = 0x10e,
    ImeComposition = 0x10f,
    Character = 0x102,
    VirtualProcessKey = 0xe5,
    CompString = 8,
    CursorPosition = 128,
    ResultString = 0x800,
    InputContext = 0x40001
};
static struct {
    unsigned refs, key, raw, length, result_length, variant;
    int open;
    char roman[KanaLimit];
    u16 composition[KanaLimit], result[KanaLimit];
} ime;
static unsigned ime_virtual_key(unsigned key) {
    ime.key = 0;
    if (ime.open && ((key >= 'A' && key <= 'Z') || key == 0xbd || key == 0xbc || key == 0xbe ||
                     (ime.raw && (key == 8 || key == 13 || key == 27 || key == 32 || key == 0x75 ||
                                  key == 0x76)))) {
        ime.key = key;
        return VirtualProcessKey;
    }
    return key;
}
static void ime_reading(int final) {
    ime.length = kana_reading(ime.roman, ime.raw, ime.composition, final);
    ime.length = kana_variant(ime.composition, ime.length, ime.variant);
}
static int ime_post(u32 flags) {
    return post(window.hwnd, ImeComposition, 0, flags);
}
static int ime_end(int commit) {
    if (!ime.raw)
        return error(87);
    if (queues[running].count > QueueLength - 2)
        return error(1816);
    if (commit) {
        ime_reading(1);
        ime.result_length = ime.length;
        memcpy(ime.result, ime.composition, 2 * ime.length);
    } else
        ime.result_length = 0;
    ime.raw = ime.length = ime.variant = 0;
    ime_post(commit ? ResultString : 0);
    return post(window.hwnd, ImeEnd, 0, 0);
}
static int ime_keystroke(unsigned key) {
    if (queues[running].count > QueueLength - 2)
        return error(1816);
    ime.result_length = 0;
    if (key == 13 || key == 27)
        return ime_end(key == 13);
    if (key == 32 || key == 0x75 || key == 0x76) {
        if (!ime.raw)
            return error(87);
        ime.variant = key == 32 ? (ime.variant + 1) % 3 : (key == 0x76 ? 2 : 0);
    } else if (key == 8) {
        if (!ime.raw)
            return error(87);
        if (ime.variant)
            ime.variant = 0;
        else if (ime.raw == 1)
            return ime_end(0);
        else
            ime.raw--;
    } else {
        if (ime.raw == KanaLimit)
            return error(122);
        if (!ime.raw)
            post(window.hwnd, ImeStart, 0, 0);
        ime.variant = 0;
        ime.roman[ime.raw++] = key == 0xbd ? '-' : key == 0xbc ? ',' : key == 0xbe ? '.' : key + 32;
    }
    ime_reading(ime.variant != 0);
    return ime_post(CompString | CursorPosition);
}
static u64 translate_message(u64 ptr) {
    access_at(ptr, 48, R);
    u32 msg = load(ptr + 8, 4);
    if (msg == WmKeyUp || msg == WmSysKeyUp)
        return 1;
    if (msg != WmKeyDown && msg != WmSysKeyDown)
        return 0;
    u64 hwnd = load(ptr, 8), key = load(ptr + 16, 8), detail = load(ptr + 24, 8);
    if (!hwnd || hwnd != window.hwnd)
        return error(1400);
    if (key == VirtualProcessKey) {
        if (!ime.key || !ime.open)
            return error(87);
        unsigned original = ime.key;
        ime.key = 0;
        return ime_keystroke(original);
    }
    const u8 *state = queues[running].keys;
    if (key == 16 || key == 17)
        return 1;
    if (key >= 'A' && key <= 'Z') {
        if (state[17] & 128)
            key -= 'A' - 1;
        else if (!((state[16] >> 7) ^ (state[0x14] & 1)))
            key += 32;
    } else if (key == 0xbd)
        key = '-';
    else if (key == 0xbc)
        key = ',';
    else if (key == 0xbe)
        key = '.';
    else if (!((key >= '0' && key <= '9') || key == 8 || key == 9 || key == 13 || key == 27 ||
               key == 32)) {
        // TranslateMessage returns nonzero for WM_KEYDOWN even if this key
        // (for example F2) has no character mapping.
        if ((key >= 0x70 && key <= 0x87) || (key >= 0x21 && key <= 0x28) || key == 0x2e)
            return 1;
        fail("unmapped virtual key", key);
    }
    return post(hwnd, msg == WmSysKeyDown ? WmSysChar : Character, key, detail);
}
static u64 ime_api(unsigned id, const u64 *a) {
    if (id == ApiImmGetContext || id == ApiImmReleaseContext || id == ApiImmGetVirtualKey) {
        if (!window.hwnd || a[0] != window.hwnd)
            return error(1400);
        if (id == ApiImmGetVirtualKey)
            return ime.key ? ime.key : VirtualProcessKey;
        if (id == ApiImmGetContext) {
            if (ime.refs == 256)
                return error(1816);
            ime.refs++;
            return InputContext;
        }
        if (!ime.refs || a[1] != InputContext)
            return error(InvalidHandle);
        ime.refs--;
        return 1;
    }
    if (!window.hwnd || a[0] != InputContext || !ime.refs) {
        error(InvalidHandle);
        return id == ApiImmGetCompositionStringW ? 0xfffffffeu : 0;
    }
    switch (id) {
    case ApiImmSetOpenStatus:
        if (!(u32)a[1] && ime.raw && !ime_end(0))
            return 0;
        ime.open = !!(u32)a[1];
        return 1;
    case ApiImmGetOpenStatus:
        return ime.open;
    case ApiImmNotifyIME:
        if ((u32)a[1] != 0x15 || (u32)a[3])
            fail("unsupported IME notification", a[1]);
        switch ((u32)a[2]) {
        case 1:
            return ime_end(1);
        case 2:
            return ime_keystroke(32);
        case 3:
            return ime_keystroke(0x75);
        case 4:
            return ime_end(0);
        default:
            fail("unsupported composition action", a[2]);
        }
    case ApiImmGetCompositionStringW: {
        u32 selector = a[1], cap = a[3];
        if (selector == CursorPosition)
            return ime.length;
        if (selector != ResultString && selector != CompString)
            fail("unsupported composition data", selector);
        unsigned length = selector == ResultString ? ime.result_length : ime.length;
        const u16 *text = selector == ResultString ? ime.result : ime.composition;
        if (!length)
            return 0xffffffffu; // IMM_ERROR_NODATA
        if (!cap)
            return 2 * length;
        if (cap < 2 * length || !a[2])
            return 0xfffffffeu;
        for (unsigned i = 0; i < length; i++)
            save(a[2] + i * 2, 2, text[i]);
        return 2 * length;
    }
    default:
        fail("unsupported IMM32 operation", id);
    }
}
