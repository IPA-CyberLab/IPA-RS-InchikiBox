// Bits 16..23 of the message contain a set 1 scan code. Bit 24
// selects the extended key, and bit 25 may merge the two modifiers.
// The virtual layouts currently have ASCII legends only.
static const char *keyboard_legend(u32 bits, char *scratch) {
    unsigned scan = (bits >> 16) & 255;
    int extended = !!(bits & (1u << 24));
    if (bits & (1u << 25)) {
        if (scan == 0x1d || scan == 0x38)
            extended = 0;
        if (scan == 0x36)
            scan = 0x2a;
    }
    if (extended) {
        switch (scan) {
        case 0x1c:
            return "Num Enter";
        case 0x1d:
            return "Right Ctrl";
        case 0x35:
            return "Num /";
        case 0x37:
            return "Prnt Scrn";
        case 0x38:
            return "Right Alt";
        case 0x45:
            return "Num Lock";
        case 0x47:
            return "Home";
        case 0x48:
            return "Up";
        case 0x49:
            return "Page Up";
        case 0x4b:
            return "Left";
        case 0x4d:
            return "Right";
        case 0x4f:
            return "End";
        case 0x50:
            return "Down";
        case 0x51:
            return "Page Down";
        case 0x52:
            return "Insert";
        case 0x53:
            return "Delete";
        case 0x5b:
            return "Left Windows";
        case 0x5c:
            return "Right Windows";
        case 0x5d:
            return "Application";
        default:
            return 0;
        }
    }
    switch (scan) {
    case 1:
        return "Esc";
    case 0x0e:
        return "Backspace";
    case 0x0f:
        return "Tab";
    case 0x1c:
        return "Enter";
    case 0x1d:
        return "Ctrl";
    case 0x2a:
        return "Shift";
    case 0x36:
        return "Right Shift";
    case 0x37:
        return "Num *";
    case 0x38:
        return "Alt";
    case 0x39:
        return "Space";
    case 0x3a:
        return "Caps Lock";
    case 0x45:
        return "Pause";
    case 0x46:
        return "Scroll Lock";
    }
    if (scan >= 0x47 && scan <= 0x53) {
        static const char *const pad[] = {"Num 7", "Num 8", "Num 9",  "Num -", "Num 4",
                                          "Num 5", "Num 6", "Num +",  "Num 1", "Num 2",
                                          "Num 3", "Num 0", "Num Del"};
        return pad[scan - 0x47];
    }
    // GetKeyNameText reports the label on the character key even when
    // the message was a release, an autorepeat, or sent with Shift.
    unsigned vk = key_from_scan(scan, 1);
    // F13..F24 have physical positions, but these layouts do not
    // provide a display name for them.
    if (vk >= 0x70 && vk <= 0x7b) {
        unsigned f = vk - 0x70 + 1, length = 0;
        scratch[length++] = 'F';
        if (f >= 10)
            scratch[length++] = '0' + f / 10;
        scratch[length++] = '0' + f % 10;
        scratch[length] = 0;
    } else {
        const SymbolKey *symbol = key_symbol(vk);
        if (symbol)
            scratch[0] = symbol->plain;
        else if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
            scratch[0] = vk;
        else
            return 0;
        scratch[1] = 0;
    }
    return scratch;
}
static u64 keyboard_name(unsigned id, const u64 *a) {
    if (!a[1] || (int)a[2] <= 0)
        return error(87);
    char scratch[4];
    const char *name = keyboard_legend(a[0], scratch);
    if (!name)
        return error(50);
    unsigned n = 0, unit = id == ApiGetKeyNameTextW ? 2 : 1;
    while (name[n] && n + 1 < (u32)a[2])
        ++n;
    u8 *d = access_at(a[1], unit * (n + 1), W);
    for (unsigned i = 0; i < n; i++)
        encode(d + i * unit, unit, name[i]);
    encode(d + n * unit, unit, 0);
    return n;
}
