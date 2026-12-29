// Character properties of the supported Japanese profile. CTYPE1 and
// CTYPE3 are bit masks. CTYPE2 is a single directionality value.
// Uncovered Unicode ranges must not silently become neutral characters.
enum {
    ClassUpper = 1,
    ClassLower = 2,
    ClassDigit = 4,
    ClassSpace = 8,
    ClassPunct = 16,
    ClassControl = 32,
    ClassBlank = 64,
    ClassHex = 128,
    ClassAlpha = 256,
    ClassDefined = 512,
    KindDiacritic = 2,
    KindSymbol = 8,
    KindKata = 16,
    KindHira = 32,
    KindHalf = 64,
    KindFull = 128,
    KindIdeograph = 256,
    KindLexical = 1024,
    KindHigh = 2048,
    KindLow = 4096,
    KindAlpha = 0x8000
};
// CT_CTYPE1 covers the Latin-1 supplement and the extra printable
// characters represented by Windows-1252. It does not change the ACP.
static int latin_class(u16 c) {
    unsigned punct = ClassDefined | ClassPunct;
    unsigned letter = ClassDefined | ClassAlpha;
    if (c >= 0xa0 && c <= 0xbf) {
        if (c == 0xa0)
            return ClassDefined | ClassSpace | ClassBlank;
        if (c == 0xad)
            return punct | ClassControl;
        if (c == 0xb2 || c == 0xb3 || c == 0xb9)
            return punct | ClassDigit;
        if (c == 0xaa || c == 0xb5 || c == 0xba)
            return punct | ClassAlpha | ClassLower;
        return punct;
    }
    if (c == 0xd7 || c == 0xf7)
        return punct;
    if (c >= 0xc0 && c <= 0xff)
        return letter | (c < 0xdf ? ClassUpper : ClassLower);
    if (c == 0x152 || c == 0x160 || c == 0x178 || c == 0x17d)
        return letter | ClassUpper;
    if (c == 0x153 || c == 0x161 || c == 0x17e || c == 0x192)
        return letter | ClassLower;
    if (c == 0x2c6 || c == 0x2dc || c == 0x20ac || c == 0x2122)
        return ClassDefined;
    if ((c >= 0x2013 && c <= 0x2014) || (c >= 0x2018 && c <= 0x201a) ||
        (c >= 0x201c && c <= 0x201e) || (c >= 0x2020 && c <= 0x2022) || c == 0x2026 ||
        c == 0x2030 || c == 0x2039 || c == 0x203a)
        return punct;
    return -1;
}
static int string_class(u16 c, unsigned type) {
    unsigned one = ClassDefined, two = 1, three = 0;
    if (c < 32 || (c >= 127 && c <= 159)) {
        one |= ClassControl;
        if (c >= 9 && c <= 13) {
            one |= ClassSpace;
            three = KindSymbol;
        }
        if (c == 0x85)
            one |= ClassSpace;
        if (c == 9)
            one |= ClassBlank;
        if (c == 9 || c == 11 || c == 31)
            two = 9;
        else if (c == 10 || c == 13 || (c >= 28 && c <= 30) || c == 0x85)
            two = 8;
        else
            two = c == 12 ? 10 : 0;
    } else if (c == 32 || c == 0x3000) {
        one |= ClassSpace | ClassBlank;
        two = 10;
        three = c == 32 ? KindHalf | KindSymbol : KindFull;
    } else if (c < 127 || (c >= 0xff01 && c <= 0xff5e)) {
        u16 a = c < 127 ? c : c - 0xfee0;
        three = c < 127 ? KindHalf : KindFull;
        unsigned upper = a >= 'A' && a <= 'Z';
        if (upper || (a >= 'a' && a <= 'z')) {
            one |= ClassAlpha | (upper ? ClassUpper : ClassLower);
            if ((a | 32) <= 'f')
                one |= ClassHex;
            three |= KindAlpha;
        } else if (a >= '0' && a <= '9') {
            one |= ClassDigit | ClassHex;
            two = 3;
        } else {
            one |= ClassPunct;
            if (a == '+' || a == '-')
                two = 4;
            else if (a == '#' || a == '$' || a == '%')
                two = 5;
            else if (a == ',' || a == '.' || a == '/' || a == ':')
                two = 7;
            else
                two = 11;
            if (a == '-' || a == '\'')
                three |= KindLexical;
            else {
                three |= KindSymbol;
                if (a == '\\' || a == '$' || a == '_' || a == '=' || a == '@' || a == '~')
                    three |= KindLexical;
            }
        }
    } else if ((c >= 0x3400 && c <= 0x4dbf) || (c >= 0x4e00 && c <= 0x9fff)) {
        one |= ClassAlpha;
        three = KindAlpha | KindIdeograph;
    } else if ((c >= 0x3041 && c <= 0x3096) || (c >= 0x30a1 && c <= 0x30fa) ||
               (c >= 0xff66 && c <= 0xff9f) || c == 0x3005 || c == 0x30fc ||
               (c >= 0x309d && c <= 0x309f) || (c >= 0x30fd && c <= 0x30ff)) {
        one |= ClassAlpha;
        three = KindAlpha;
        if (c == 0x30fc)
            three |= KindDiacritic | KindHira | KindKata;
        else if (c >= 0xff66)
            three |= KindHalf | KindKata;
        else if (c != 0x3005)
            three |= c < 0x30a0 ? KindHira : KindFull | KindKata;
    } else if (c == 0x309b || c == 0x309c) {
        two = 11;
        three = KindLexical | KindFull | KindHira | KindKata | KindSymbol | KindDiacritic;
    } else if (c == 0x3001 || c == 0x3002 || (c >= 0x3008 && c <= 0x3011) || c == 0x30fb ||
               (c >= 0xff61 && c <= 0xff65)) {
        one |= ClassPunct;
        two = 11;
        three = c >= 0xff61 ? KindHalf | KindSymbol : KindFull;
    } else if (c >= 0xd800 && c <= 0xdfff) {
        one = 0;
        three = c < 0xdc00 ? KindHigh : KindLow;
    } else
        return type == 1 ? latin_class(c) : -1;
    return type == 1 ? one : type == 2 ? two : three;
}
static u32 character_types(const u64 *a) {
    u32 type = a[0];
    if (!a[1] || !a[3] || a[1] == a[3] || !(int)a[2])
        return error(87);
    if (type != 1 && type != 2 && type != 4)
        return error(1004);
    unsigned n = nls_length(a[1], a[2], 2, 1);
    const u8 *p = access_at(a[1], 2 * n, R);
    // Validate and snapshot the entire result before writing any output.
    for (unsigned i = 0; i < n; i++) {
        int v = string_class(decode(p + 2 * i, 2), type);
        if (v < 0)
            return error(50);
        encode(nls_work.bytes + 2 * i, 2, v);
    }
    memcpy(access_at(a[3], 2 * n, W), nls_work.bytes, 2 * n);
    return 1;
}
