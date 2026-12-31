// One input locale per virtual desktop. Its HKL is an opaque guest
// handle. The IME handles composition separately.
enum { JapaneseHkl = 0x04110411, NoKeyChar = -2, UnsupportedKeyChar = -1 };
typedef struct {
    u8 vk, scan, plain, shifted;
} SymbolKey;
static const SymbolKey symbol_101[] = {
    {0xba, 0x27, ';', ':'}, {0xbb, 0x0d, '=', '+'},  {0xbc, 0x33, ',', '<'},
    {0xbd, 0x0c, '-', '_'}, {0xbe, 0x34, '.', '>'},  {0xbf, 0x35, '/', '?'},
    {0xc0, 0x29, 96, '~'},  {0xdb, 0x1a, '[', '{'},  {0xdc, 0x2b, '\\', '|'},
    {0xdd, 0x1b, ']', '}'}, {0xde, 0x28, '\'', '"'}, {0xe2, 0x56, '\\', '|'}};
static const SymbolKey symbol_106[] = {
    {0xba, 0x28, ':', '*'}, {0xbb, 0x27, ';', '+'}, {0xbc, 0x33, ',', '<'},
    {0xbd, 0x0c, '-', '='}, {0xbe, 0x34, '.', '>'}, {0xbf, 0x35, '/', '?'},
    {0xc0, 0x1a, '@', 96},  {0xdb, 0x1b, '[', '{'}, {0xdc, 0x7d, '\\', '|'},
    {0xdd, 0x2b, ']', '}'}, {0xde, 0x0d, '^', '~'}, {0xe2, 0x73, '\\', '_'}};
_Static_assert(sizeof symbol_101 == sizeof symbol_106, "same OEM key count");
enum { SymbolCount = sizeof symbol_101 / sizeof *symbol_101 };
static const SymbolKey *key_symbols(void) {
    return keyboard_model == 106 ? symbol_106 : symbol_101;
}
static unsigned shifted_digit(unsigned index) {
    // Index zero is Shift+0. No character on the 106-key arrangement.
    const char *row = keyboard_model == 106 ? "\0!\"#$%&'()" : ")!@#$%^&*(";
    return row[index];
}
static const SymbolKey *key_symbol(u32 key) {
    const SymbolKey *symbol_keys = key_symbols();
    for (unsigned i = 0; i < SymbolCount; ++i)
        if (symbol_keys[i].vk == key)
            return &symbol_keys[i];
    return 0;
}
static int keypad_char(u32 key) {
    if (key >= 0x60 && key <= 0x6f)
        return "0123456789*+\0-./"[key - 0x60];
    return 0;
}
static int key_character(u32 key, const u8 *state) {
    unsigned shift = state[16] >> 7, ctrl = state[17] >> 7;
    if ((key >= 16 && key <= 18) || (key >= 0xa0 && key <= 0xa5) || key == 0x14 ||
        (key >= 0x21 && key <= 0x28) || key == 0x2d || key == 0x2e || (key >= 0x70 && key <= 0x87))
        return NoKeyChar;
    if (key == 0x0c || key == 0x2c || (key >= 0x5b && key <= 0x5d) || key == 0x90 || key == 0x91 ||
        (keyboard_model == 101 && key == 0xc1))
        return NoKeyChar;
    if (ctrl && (state[18] & 128))
        return UnsupportedKeyChar;
    if (key >= 'A' && key <= 'Z') {
        if (ctrl)
            return key - 'A' + 1;
        return (shift ^ (state[20] & 1)) ? (int)key : (int)key + 'a' - 'A';
    }
    if (ctrl) {
        switch (key) {
        case 8:
            return 127;
        case 13:
            return 10;
        case 27:
        case 0xdb:
            return 27;
        case 0xdc:
            return 28;
        case 0xdd:
            return 29;
        default:
            return NoKeyChar;
        }
    }
    if (key == 8 || key == 9 || key == 13 || key == 27 || key == 32)
        return key;
    if (key >= '0' && key <= '9') {
        if (!shift)
            return key;
        int ch = shifted_digit(key - '0');
        return ch ? ch : NoKeyChar;
    }
    int pad = keypad_char(key);
    if (pad)
        return pad;
    const SymbolKey *k = key_symbol(key);
    if (k)
        return shift ? k->shifted : k->plain;
    return UnsupportedKeyChar;
}
static u16 key_for_character(u16 c) {
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 'A';
    if (c >= 'A' && c <= 'Z')
        return 0x100 | c;
    if ((c >= '0' && c <= '9') || c == 8 || c == 9 || c == 13 || c == 27 || c == 32)
        return c;
    if (c && c <= 26)
        return 0x200 | ('A' + c - 1);
    for (unsigned i = 0; i < 10; ++i)
        if (c && c == shifted_digit(i))
            return 0x100 | ('0' + i);
    // Both the Yen and Ro positions can yield U+005C. Prefer Yen
    // for reverse lookup, but retain the actual scan on input.
    const SymbolKey *symbols = key_symbols();
    for (unsigned i = 0; i < SymbolCount; ++i) {
        const SymbolKey *k = symbols + i;
        if (k->plain == c)
            return k->vk;
        if (k->shifted == c)
            return 0x100 | k->vk;
    }
    return 0xffff;
}
static u64 keyboard_layout(unsigned id, const u64 *a) {
    switch (id) {
    case ApiGetKeyboardLayout:
        if (!(u32)a[0])
            return JapaneseHkl;
        for (unsigned i = 0; i < thread_count; ++i)
            if ((thread_memory & (1u << i)) && thread_id(i) == (u32)a[0])
                return JapaneseHkl;
        return error(50);
    case ApiGetKeyboardLayoutNameA:
    case ApiGetKeyboardLayoutNameW: {
        if (!a[0])
            return error(87);
        unsigned unit = id == ApiGetKeyboardLayoutNameW ? 2 : 1;
        u8 *dest = access_at(a[0], 9 * unit, W);
        for (unsigned i = 0; i < 9; i++)
            encode(dest + i * unit, unit, "00000411"[i]);
        return 1;
    }
    case ApiGetKeyboardLayoutList:
        if (!(u32)a[0])
            return 1;
        if ((int)a[0] < 0 || !a[1])
            return error(87);
        save(a[1], 8, JapaneseHkl);
        return 1;
    case ApiGetKeyboardType:
        switch ((u32)a[0]) {
        case 0:
            return keyboard_model == 106 ? 7 : 4;
        case 1:
            return 0; // no hardware OEM subtype
        case 2:
            return 12;
        default:
            return error(87);
        }
    default:
        fail("keyboard layout operation", id);
    }
}
static u64 convert_key(unsigned id, const u64 *a) {
    int wide = id == ApiToUnicode || id == ApiToUnicodeEx;
    u64 layout = id == ApiToUnicodeEx ? a[6] : id == ApiToAsciiEx ? a[5] : 0;
    if (layout && layout != JapaneseHkl)
        return error(50);
    u32 flags = a[wide ? 5 : 4];
    if (!a[3] || (wide && (int)a[4] <= 0))
        return error(87);
    if (flags & ~(wide ? 7u : 1u))
        return error(50);
    if (wide && (u32)a[4] > ConversionLimit)
        return error(8);
    int v = NoKeyChar;
    if (!(a[1] & 0x8000) || (flags & 2)) {
        const u8 *state = a[2] ? access_at(a[2], 256, R) : queues[running].keys;
        v = key_character(a[0], state);
        if (v == UnsupportedKeyChar)
            return error(50);
    }
    // The comparison systems clear the entire requested UTF-16
    // extent even for a break code. ToAscii preserves the high byte.
    if (wide) {
        unsigned extent = (u32)a[4] * 2;
        u8 *out = access_at(a[3], extent, W);
        memset(out, 0, extent);
        if (v != NoKeyChar)
            encode(out, 2, v);
    } else if (v != NoKeyChar)
        save(a[3], 1, v);
    return v != NoKeyChar;
}
