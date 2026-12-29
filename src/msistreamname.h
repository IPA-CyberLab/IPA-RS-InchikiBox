#pragma once
typedef struct {
    const u16 *s;
    unsigned n;
} MsiText;
// MSI uses a compact alphabet independent of the database code page.
// Keep the table prefix separate from names for ordinary streams.
static int msi_alphabet(u16 ch) {
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    if (ch >= 'A' && ch <= 'Z')
        return ch - 'A' + 10;
    if (ch >= 'a' && ch <= 'z')
        return ch - 'a' + 36;
    return ch == '.' ? 62 : ch == '_' ? 63 : -1;
}
static unsigned msi_encoded(MsiText name, u16 *dest, int table) {
    unsigned k = 0;
    if (table)
        dest[k++] = 0x4840;
    for (unsigned i = 0; i < name.n;) {
        if (k == 31)
            return 0;
        u16 ch = name.s[i++];
        int lo = msi_alphabet(ch), hi = i < name.n ? msi_alphabet(name.s[i]) : -1;
        if (lo < 0) {
            if ((ch >= 0x3800 && ch <= 0x4840) || !ch)
                return 0;
            dest[k++] = ch;
        } else if (hi < 0)
            dest[k++] = 0x4800 + lo;
        else {
            i++;
            dest[k++] = 0x3800 + lo + hi * 64;
        }
    }
    return name.n ? k : 0;
}
