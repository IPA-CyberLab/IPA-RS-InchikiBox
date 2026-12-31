#include "keylayout.h"
// Subset of Windows virtual keys for which the connected client sends
// complete presses. Use keyboard scan set 1, with E0 in the high byte.
static u16 scan_code(u32 key) {
    static const u8 letters[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17,
                                   0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13,
                                   0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
    static const u8 nav[8] = {0x49, 0x51, 0x4f, 0x47, 0x4b, 0x48, 0x4d, 0x50};
    if (key >= 'A' && key <= 'Z')
        return letters[key - 'A'];
    if (key >= '1' && key <= '9')
        return key - '1' + 2;
    if (key >= 33 && key <= 40)
        return 0xe000 | nav[key - 33];
    if (key >= 0x70 && key <= 0x79)
        return 0x3b + key - 0x70;
    switch (key) {
    case '0':
        return 11;
    case 8:
        return 14;
    case 9:
        return 15;
    case 13:
        return 28;
    case 16:
    case 0xa0:
        return 42;
    case 0xa1:
        return 54;
    case 17:
    case 0xa2:
        return 29;
    case 0xa3:
        return 0xe01d;
    case 18:
    case 0xa4:
        return 56;
    case 0xa5:
        return 0xe038;
    case 0x14:
        return 58;
    case 27:
        return 1;
    case 32:
        return 57;
    case 45:
        return 0xe052;
    case 46:
        return 0xe053;
    case 0x7a:
        return 87;
    case 0x7b:
        return 88;
    default: {
        const SymbolKey *symbol = key_symbol(key);
        return symbol ? symbol->scan : 0;
    }
    }
}
static unsigned map_key(unsigned code, unsigned kind) {
    if (kind == 0 || kind == 4) {
        unsigned scan = scan_code(code);
        // On both comparison systems the navigation VKs produce the
        // low scan byte in this direction, even with VK_TO_VSC_EX.
        // The keyboard message still carries its extended-key bit.
        if (scan)
            return kind && (code == 0xa3 || code == 0xa5) ? scan : scan & 255;
    } else if (kind == 1 || kind == 3) {
        if (code)
            for (unsigned k = 1; k < 256; k++) {
                if (kind == 3 && (k == 16 || k == 17 || k == 18))
                    continue;
                if (scan_code(k) != code)
                    continue;
                if (kind == 1 && (k == 0xa0 || k == 0xa1))
                    return 16;
                if (kind == 1 && (k == 0xa2 || k == 0xa3))
                    return 17;
                if (kind == 1 && (k == 0xa4 || k == 0xa5))
                    return 18;
                return k;
            }
    } else if (kind == 2) {
        if (code == 8 || code == 9 || code == 13 || code == 27 || code == 32 ||
            (code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z'))
            return code;
        const SymbolKey *symbol = key_symbol(code);
        if (symbol)
            return symbol->plain;
        if (scan_code(code))
            return 0;
    }
    return error(50);
}
static u32 key_detail(u32 key, int up) {
    u16 scan = scan_code(key);
    if (!scan)
        fail("key scan code", key);
    return 1u | ((u32)(scan & 255) << 16) | (scan >> 8 ? 1u << 24 : 0) | (up ? 0xc0000000u : 0);
}
// Only hardware-origin records are tagged. PostMessage cannot mutate the
// queue keyboard snapshot. PM_NOREMOVE must leave it untouched as well.
static void key_transition(MessageQueue *q, unsigned key, int up) {
    if (key >= 256)
        fail("key transition", key);
    u8 bits = (q->keys[key] & 1) | (up ? 0 : 128);
    q->keys[key] = bits;
    if (key == 16 || key == 17) {
        unsigned left = key == 16 ? 0xa0 : 0xa2;
        q->keys[left] = bits;
        q->keys[key] |= q->keys[left + 1] & 128;
    }
}
static u64 key_api(unsigned id, const u64 *a) {
    u8 *state = queues[running].keys;
    switch (id) {
    case ApiGetKeyboardLayout:
    case ApiGetKeyboardLayoutList:
    case ApiGetKeyboardLayoutNameA:
    case ApiGetKeyboardLayoutNameW:
    case ApiGetKeyboardType:
        return keyboard_layout(id, a);
    case ApiToAscii:
    case ApiToAsciiEx:
    case ApiToUnicode:
    case ApiToUnicodeEx:
        return convert_key(id, a);
    case ApiMapVirtualKeyExW:
    case ApiMapVirtualKeyExA:
        if (a[2] && a[2] != JapaneseHkl)
            return error(50);
        return map_key(a[0], a[1]);
    case ApiMapVirtualKeyW:
    case ApiMapVirtualKeyA:
        return map_key(a[0], a[1]);
    case ApiVkKeyScanA:
    case ApiVkKeyScanW:
    case ApiVkKeyScanExA:
    case ApiVkKeyScanExW:
        if ((id == ApiVkKeyScanExA || id == ApiVkKeyScanExW) && a[1] && a[1] != JapaneseHkl) {
            error(50);
            return 0xffff;
        }
        return key_for_character(id == ApiVkKeyScanA || id == ApiVkKeyScanExA ? (u8)a[0]
                                                                              : (u16)a[0]);
    }
    if (id == ApiGetKeyState) {
        u32 k = a[0];
        if (k >= 256)
            return error(87);
        return ((state[k] & 128) ? 0xff80 : 0) | (state[k] & 1);
    }
    if (!a[0])
        return error(87);
    if (id == ApiGetKeyboardState)
        memcpy(access_at(a[0], 256, W), state, 256);
    else if (id == ApiSetKeyboardState)
        memcpy(state, access_at(a[0], 256, R), 256);
    else
        fail("unknown keyboard API", id);
    return 1;
}
