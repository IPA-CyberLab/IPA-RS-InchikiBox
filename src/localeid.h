// Locale aliases are internal to the guest. In particular, neither LC_* nor
// the language configured on the Linux host participates in the lookup.
enum {
    LocaleJaJapan = 0x411,
    LocaleJa = 0x11,
    LocaleEnUs = 0x409,
    LocaleEn = 9,
    LocaleInvariant = 0x7f,
    // The two spellings have the same external LCID. Keep separate keys
    // internally so that a name query preserves the script and region.
    LocaleCustom = 0x1000,
    LocaleJaScriptJapan = 0x10000,
    LocaleJaScript,
    LocaleNameUnits = 85,
    AllowNeutral = 0x8000000
};
static const struct {
    u32 id, specific;
    const u16 *name;
} locale_names[] = {{LocaleJaJapan, LocaleJaJapan, u"ja-JP"},
                    {LocaleJaScriptJapan, LocaleJaJapan, u"ja-Jpan-JP"},
                    {LocaleJaScript, LocaleJaJapan, u"ja-Jpan"},
                    {LocaleJa, LocaleJaJapan, u"ja"},
                    {LocaleEnUs, LocaleEnUs, u"en-US"},
                    {LocaleEn, LocaleEnUs, u"en"},
                    {LocaleInvariant, LocaleInvariant, u""}};
static int scripted_locale(u32 id) {
    return id == LocaleJaScript || id == LocaleJaScriptJapan;
}
static unsigned guest_lcid(u32 id) {
    if (!id || id == 0x400 || id == 0x800 || id == 0xc00 || id == LocaleCustom)
        return profile.language;
    if (scripted_locale(id))
        return 0;
    for (unsigned i = 0; i < sizeof locale_names / sizeof *locale_names; i++)
        if (locale_names[i].id == id)
            return id;
    return 0;
}
static u32 specific_locale(u32 id) {
    for (unsigned i = 0; i < sizeof locale_names / sizeof *locale_names; i++)
        if (locale_names[i].id == id)
            return locale_names[i].specific;
    return 0;
}
static const u16 *locale_tag(u32 id) {
    for (unsigned i = 0; i < sizeof locale_names / sizeof *locale_names; i++)
        if (locale_names[i].id == id)
            return locale_names[i].name;
    return 0;
}
static unsigned ascii_lower_unit(unsigned c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static int locale_equal(const u16 *lower, const u16 *canonical) {
    for (unsigned i = 0;; i++) {
        if (lower[i] != ascii_lower_unit(canonical[i]))
            return 0;
        if (!lower[i])
            return 1;
    }
}
enum { NameLookup, NameResolve, NameValidate };
static u32 named_locale(u64 ptr, int mode) {
    if (!ptr)
        return mode == NameValidate ? 0 : profile.language;
    u16 tag[LocaleNameUnits];
    unsigned n = 0;
    while (n < LocaleNameUnits) {
        tag[n] = ascii_lower_unit(load(ptr + 2 * n, 2));
        if (!tag[n])
            break;
        n++;
    }
    if (n == LocaleNameUnits)
        return 0;
    if (locale_equal(tag, u"!x-sys-default-locale"))
        return mode == NameValidate ? 0 : profile.language;
    for (unsigned i = 0; i < n; i++) {
        unsigned c = tag[i];
        if (c == '_')
            tag[i] = '-';
        else if (c != '-' && !(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9'))
            return 0;
    }
    for (;;) {
        for (unsigned i = 0; i < sizeof locale_names / sizeof *locale_names; i++)
            if (locale_equal(tag, locale_names[i].name))
                return locale_names[i].id;
        if (mode != NameResolve)
            return 0;
        while (n && tag[n - 1] != '-')
            n--;
        if (n <= 1)
            return LocaleInvariant;
        tag[--n] = 0;
    }
}
static u32 copy_locale_tag(const u16 *name, u64 out, int capacity) {
    if (!name || capacity < 0 || (capacity && !out))
        return error(87);
    unsigned count = 1;
    while (name[count - 1])
        count++;
    if (!capacity)
        return count;
    unsigned write = count < (unsigned)capacity ? count : (unsigned)capacity;
    u8 *dst = access_at(out, 2 * write, W);
    for (unsigned i = 0; i + 1 < write; i++)
        encode(dst + 2 * i, 2, name[i]);
    encode(dst + 2 * (write - 1), 2, 0);
    if (write != count)
        return error(122);
    return count;
}
static u32 lookup_locale(unsigned id, const u64 *a) {
    u32 lcid;
    switch (id) {
    case ApiIsValidLocale:
        lcid = guest_lcid(a[0]);
        return (u32)a[0] && (u32)a[0] != 0x400 && (u32)a[0] != 0x800 && lcid &&
               specific_locale(lcid) == lcid;
    case ApiIsValidLocaleName:
        return !!named_locale(a[0], NameValidate);
    case ApiLocaleNameToLCID:
        if ((u32)a[1] & ~AllowNeutral)
            return error(87);
        lcid = named_locale(a[0], NameLookup);
        if (!lcid)
            return error(87);
        if (scripted_locale(lcid))
            return LocaleCustom;
        return (a[1] & AllowNeutral) ? lcid : specific_locale(lcid);
    case ApiLCIDToLocaleName:
        if ((u32)a[3] & ~AllowNeutral)
            return error(87);
        lcid = guest_lcid(a[0]);
        if (!(a[3] & AllowNeutral))
            lcid = specific_locale(lcid);
        return copy_locale_tag(locale_tag(lcid), a[1], a[2]);
    case ApiResolveLocaleName:
        lcid = named_locale(a[0], NameResolve);
        return copy_locale_tag(locale_tag(specific_locale(lcid)), a[1], a[2]);
    default:
        fail("unknown locale lookup", id);
    }
}
