// Unsigned arithmetic keeps both limits of the signed Windows INT range
// representable, and track partial conversions separately.
static u32 read_control_number(const u16 *s, int sign, int *ok) {
    *ok = 0;
    int negative = 0;
    while (*s == ' ')
        s++;
    while (sign && *s == '-') {
        negative = !negative;
        s++;
    }
    u32 max = sign ? negative ? 0x80000000u : 0x7fffffffu : 0xffffffffu;
    u32 v = 0;
    const u16 *start = s;
    while (*s) {
        unsigned n = *s - '0';
        if (*s >= 0xff10 && *s <= 0xff19)
            n = *s - 0xff10;
        else if (*s >= 0x0660 && *s <= 0x0669)
            n = *s - 0x0660;
        else if (*s >= 0x06f0 && *s <= 0x06f9)
            n = *s - 0x06f0;
        else if (*s == 0x3007)
            n = 0;
        if (n > 9)
            break;
        s++;
        if (v > (max - n) / 10)
            return 0;
        v = v * 10 + n;
    }
    *ok = s > start && !*s && !(sign && v == 0x80000000u);
    return negative ? 0u - v : v;
}
static unsigned write_control_number(u16 *s, u32 v, int sign) {
    unsigned n = 0;
    if (sign && (int)v < 0) {
        s[n++] = '-';
        // The comparison systems emit "-0" for INT_MIN in SetDlgItemInt.
        v = (0u - v) & 0x7fffffffu;
    }
    unsigned first = n;
    do {
        s[n++] = '0' + v % 10;
        v /= 10;
    } while (v);
    for (unsigned i = first, j = n - 1; i < j; i++, j--) {
        u16 t = s[i];
        s[i] = s[j];
        s[j] = t;
    }
    s[n] = 0;
    return n;
}
