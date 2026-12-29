// Only declarations with explicit semantics in this profile are accepted.
// The compatibility target, the tested OS versions and DPI are independent.
enum { DpiUnaware = 1, DpiSystem, DpiMonitor, DpiMonitorV2, DpiScaled };
typedef struct {
    unsigned legacy_dpi, current_dpi, common_controls, tested;
    u16 highest[4];
} ManifestPolicy;
static ManifestPolicy app_policy;
static int xml_ascii_ieq(XmlSlice name, const char *lower) {
    unsigned i = 0;
    for (; i < name.n && lower[i]; i++) {
        u8 c = name.p[i];
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (c != (u8)lower[i])
            return 0;
    }
    return i == name.n && !lower[i];
}
static XmlSlice xml_trim(XmlSlice v) {
    xml_space(&v);
    while (v.n) {
        u8 c = v.p[v.n - 1];
        if (c != ' ' && c != '\r' && c != '\n' && c != '\t')
            break;
        v.n--;
    }
    return v;
}
static int xml_tested(ManifestPolicy *policy, XmlSlice value) {
    u16 part[4];
    if (policy->tested == 64)
        return 0;
    for (unsigned i = 0; i < 4; i++) {
        if (i && !xml_eat(&value, "."))
            return 0;
        unsigned n = 0, digits = 0;
        while (value.n && *value.p >= '0' && *value.p <= '9') {
            n = n * 10 + *value.p - '0';
            if (++digits > 5 || n > 65535)
                return 0;
            value.p++;
            value.n--;
        }
        if (!digits)
            return 0;
        part[i] = n;
    }
    if (value.n)
        return 0;
    for (unsigned i = 0; i < 4; i++)
        if (part[i] != policy->highest[i]) {
            if (part[i] > policy->highest[i])
                memcpy(policy->highest, part, sizeof part);
            break;
        }
    policy->tested++;
    return 1;
}
static int xml_dpi(ManifestPolicy *policy, XmlSlice text, int legacy) {
    if (legacy) {
        if (policy->legacy_dpi)
            return 0;
        text = xml_trim(text);
        policy->legacy_dpi = xml_ascii_ieq(text, "true/pm") ? DpiMonitor
                             : xml_ascii_ieq(text, "true") ? DpiSystem
                             : xml_ascii_ieq(text, "false") ? DpiUnaware : 0;
        return !!policy->legacy_dpi;
    }
    if (policy->current_dpi)
        return 0;
    // The first recognized value wins. Reject unsupported names instead
    // of silently accepting an unimplemented fallback policy.
    for (;;) {
        unsigned i = 0;
        while (i < text.n && text.p[i] != ',')
            i++;
        XmlSlice item = xml_trim((XmlSlice){text.p, i});
        unsigned dpi = xml_ascii_ieq(item, "permonitorv2") ? DpiMonitorV2
                       : xml_ascii_ieq(item, "permonitor") ? DpiMonitor
                       : xml_ascii_ieq(item, "system") ? DpiSystem
                       : xml_ascii_ieq(item, "unaware") ? DpiUnaware : 0;
        if (!dpi)
            return 0;
        if (!policy->current_dpi)
            policy->current_dpi = dpi;
        if (i == text.n)
            return 1;
        text.p += i + 1;
        text.n -= i + 1;
    }
}
static unsigned process_dpi(void) {
    return app_policy.current_dpi ? app_policy.current_dpi
           : app_policy.legacy_dpi ? app_policy.legacy_dpi : DpiUnaware;
}
static int xml_controls(const XmlElement *e) {
    XmlSlice language = xml_attr(e, "language");
    if (!xml_is(xml_attr(e, "name"), "Microsoft.Windows.Common-Controls") ||
        !xml_is(xml_attr(e, "type"), "win32") ||
        !xml_is(xml_attr(e, "version"), "6.0.0.0") ||
        !xml_ascii_ieq(xml_attr(e, "publicKeyToken"), "6595b64144ccf1df") ||
        !xml_is(xml_attr(e, "processorArchitecture"), "*") ||
        (language.p && !xml_is(language, "*")))
        return 0;
    return 1;
}
static int xml_required(const XmlElement *e) {
    if (e->kind == Dependency)
        return e->children == (1u << DependentAssembly);
    if (e->kind == DependentAssembly)
        return e->children == (1u << DependencyIdentity);
    if (e->kind == AppSettings)
        return e->children == (1u << WindowsSettings);
    if (e->kind == WindowsSettings)
        return !!e->children;
    if (e->kind == Application && (e->children & (1u << MaxTested)))
        return !!(e->children & (1u << SupportedOS));
    return 1;
}
