// Read the application manifest without a system XML parser, a resolver,
// a filesystem or a network. Tokens are bounded slices of immutable input.
#include "utf8.h"
typedef struct {
    const u8 *p;
    unsigned n;
} XmlSlice;
typedef struct {
    XmlSlice name, value;
} XmlAttribute;
enum {
    Assembly = 1,
    Identity,
    Description,
    Compatibility,
    Application,
    SupportedOS,
    TrustInfo,
    Security,
    Privileges,
    ExecutionLevel,
    MaxTested,
    Dependency,
    DependentAssembly,
    DependencyIdentity,
    AppSettings,
    WindowsSettings,
    DpiAware,
    DpiAwareness,
    XmlDepth = 6,
    XmlAttributes = 16
};
typedef struct {
    XmlSlice name;
    XmlAttribute attr[XmlAttributes];
    unsigned count, kind, children;
} XmlElement;
enum { LegacyApps, Windows81Apps, Windows11Apps };
static int xml_match(XmlSlice a, XmlSlice b) {
    if (a.n != b.n)
        return 0;
    for (unsigned i = 0; i < a.n; i++)
        if (a.p[i] != b.p[i])
            return 0;
    return 1;
}
static int xml_is(XmlSlice a, const char *key) {
    unsigned i = 0;
    while (key[i] && i < a.n && a.p[i] == (u8)key[i])
        i++;
    return i == a.n && !key[i];
}
static int xml_eat(XmlSlice *s, const char *token) {
    unsigned i = 0;
    while (token[i]) {
        if (i >= s->n || s->p[i] != (u8)token[i])
            return 0;
        i++;
    }
    s->p += i;
    s->n -= i;
    return 1;
}
static int xml_space(XmlSlice *s) {
    unsigned n = s->n;
    while (s->n && (*s->p == ' ' || *s->p == '\n' || *s->p == '\r' || *s->p == '\t')) {
        s->p++;
        s->n--;
    }
    return n != s->n;
}
static int xml_name(XmlSlice *s, XmlSlice *name) {
    unsigned part = 0, colon = 0, i = 0;
    while (i < s->n) {
        u8 c = s->p[i];
        if (c == ':') {
            if (colon || !part)
                return 0;
            part = 0;
            colon = 1;
        } else if (c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (part && (c == '-' || c == '.' || (c >= '0' && c <= '9'))))
            part++;
        else
            break;
        i++;
    }
    if (!part || i > 127)
        return 0;
    *name = (XmlSlice){s->p, i};
    s->p += i;
    s->n -= i;
    return 1;
}
static XmlSlice xml_attr(const XmlElement *e, const char *name) {
    for (unsigned i = 0; i < e->count; i++)
        if (xml_is(e->attr[i].name, name))
            return e->attr[i].value;
    return (XmlSlice){0};
}
static int xml_attributes(XmlSlice *s, XmlElement *e, int declaration, int *empty) {
    *empty = 0;
    for (;;) {
        int space = xml_space(s);
        if (xml_eat(s, declaration ? "?>" : ">"))
            return 1;
        if (!declaration && xml_eat(s, "/>")) {
            *empty = 1;
            return 1;
        }
        if (!space || e->count == XmlAttributes)
            return 0;
        XmlAttribute *a = e->attr + e->count;
        if (!xml_name(s, &a->name))
            return 0;
        for (unsigned i = 0; i < e->count; i++)
            if (xml_match(a->name, e->attr[i].name))
                return 0;
        xml_space(s);
        if (!xml_eat(s, "="))
            return 0;
        xml_space(s);
        if (!s->n || (*s->p != '\'' && *s->p != '"'))
            return 0;
        unsigned quote = *s->p, at = 1;
        while (at < s->n && s->p[at] != quote) {
            if (s->p[at] == '<' || s->p[at] == '&')
                return 0;
            at++;
        }
        if (at == s->n)
            return 0;
        a->value = (XmlSlice){s->p + 1, at - 1};
        e->count++;
        s->p += at + 1;
        s->n -= at + 1;
    }
}
static XmlSlice xml_namespace(const XmlElement *stack, unsigned depth, XmlSlice *local) {
    XmlSlice prefix = {0};
    for (unsigned i = 0; i < local->n; i++)
        if (local->p[i] == ':') {
            prefix = (XmlSlice){local->p, i};
            local->p += i + 1;
            local->n -= i + 1;
            break;
        }
    while (depth) {
        const XmlElement *e = stack + --depth;
        for (unsigned i = 0; i < e->count; i++) {
            XmlSlice key = e->attr[i].name;
            if (!prefix.n ? xml_is(key, "xmlns")
                          : (xml_eat(&key, "xmlns:") && xml_match(key, prefix)))
                return e->attr[i].value;
        }
    }
    return (XmlSlice){0};
}
static int xml_kind(XmlElement *stack, unsigned depth) {
    XmlElement *e = stack + depth;
    unsigned parent = depth ? stack[depth - 1].kind : 0;
    XmlSlice name = e->name, ns = xml_namespace(stack, depth + 1, &name);
    if (xml_is(ns, "urn:schemas-microsoft-com:asm.v1")) {
        if (!parent && xml_is(name, "assembly") && xml_is(xml_attr(e, "manifestVersion"), "1.0"))
            return Assembly;
        if (parent == Assembly && xml_is(name, "assemblyIdentity"))
            return Identity;
        if (parent == Assembly && xml_is(name, "description"))
            return Description;
        if (parent == Assembly && xml_is(name, "dependency"))
            return Dependency;
        if (parent == Dependency && xml_is(name, "dependentAssembly"))
            return DependentAssembly;
        if (parent == DependentAssembly && xml_is(name, "assemblyIdentity"))
            return DependencyIdentity;
    }
    if (xml_is(ns, "urn:schemas-microsoft-com:compatibility.v1")) {
        if (parent == Assembly && xml_is(name, "compatibility"))
            return Compatibility;
        if (parent == Compatibility && xml_is(name, "application"))
            return Application;
        if (parent == Application && xml_is(name, "supportedOS"))
            return SupportedOS;
        if (parent == Application && xml_is(name, "maxversiontested"))
            return MaxTested;
    }
    if (xml_is(ns, "urn:schemas-microsoft-com:asm.v3")) {
        if (parent == Assembly && xml_is(name, "application"))
            return AppSettings;
        if (parent == AppSettings && xml_is(name, "windowsSettings"))
            return WindowsSettings;
        if (parent == Assembly && xml_is(name, "trustInfo"))
            return TrustInfo;
        if (parent == TrustInfo && xml_is(name, "security"))
            return Security;
        if (parent == Security && xml_is(name, "requestedPrivileges"))
            return Privileges;
        if (parent == Privileges && xml_is(name, "requestedExecutionLevel")) {
            XmlSlice ui = xml_attr(e, "uiAccess");
            if (xml_is(xml_attr(e, "level"), "asInvoker") && (!ui.p || xml_is(ui, "false")))
                return ExecutionLevel;
        }
    }
    if (parent == WindowsSettings) {
        if (xml_is(ns, "http://schemas.microsoft.com/SMI/2005/WindowsSettings") &&
            xml_is(name, "dpiAware"))
            return DpiAware;
        if (xml_is(ns, "http://schemas.microsoft.com/SMI/2016/WindowsSettings") &&
            xml_is(name, "dpiAwareness"))
            return DpiAwareness;
    }
    return 0;
}
static int xml_allowed(const XmlElement *e) {
    for (unsigned i = 0; i < e->count; i++) {
        XmlSlice name = e->attr[i].name;
        if (xml_is(name, "xmlns"))
            continue;
        if (xml_eat(&name, "xmlns:")) {
            if (xml_is(name, "xml") || xml_is(name, "xmlns") || !e->attr[i].value.n)
                return 0;
            continue;
        }
        if (e->kind == Assembly && xml_is(name, "manifestVersion"))
            continue;
        if ((e->kind == Identity || e->kind == DependencyIdentity) &&
            (xml_is(name, "name") || xml_is(name, "type") || xml_is(name, "version") ||
             xml_is(name, "processorArchitecture") || xml_is(name, "publicKeyToken") ||
             xml_is(name, "language")))
            continue;
        if ((e->kind == SupportedOS || e->kind == MaxTested) && xml_is(name, "Id"))
            continue;
        if (e->kind == ExecutionLevel && (xml_is(name, "level") || xml_is(name, "uiAccess")))
            continue;
        return 0;
    }
    return 1;
}
static int xml_os(XmlSlice s) {
    u8 key[38];
    if (s.n != sizeof key)
        return -1;
    for (unsigned i = 0; i < s.n; i++) {
        u8 c = s.p[i];
        if (c >= 'A' && c <= 'F')
            c += 'a' - 'A';
        key[i] = c;
        if (i == 0 || i == 37 || i == 9 || i == 14 || i == 19 || i == 24) {
            if (c != (i == 0 ? '{' : i == 37 ? '}' : '-'))
                return -1;
        } else if (!((c >= 'a' && c <= 'f') || (c >= '0' && c <= '9')))
            return -1;
    }
    s.p = key;
    if (xml_is(s, "{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"))
        return Windows11Apps;
    if (xml_is(s, "{1f676c76-80e1-4239-95bb-83d0f6d0da78}"))
        return Windows81Apps;
    return LegacyApps;
}
static int xml_decl(XmlSlice *s) {
    XmlElement e = {0};
    int empty;
    if (!xml_attributes(s, &e, 1, &empty) || !e.count || !xml_is(e.attr[0].name, "version") ||
        !xml_is(e.attr[0].value, "1.0"))
        return 0;
    unsigned i = 1;
    if (i < e.count && xml_is(e.attr[i].name, "encoding")) {
        XmlSlice value = e.attr[i++].value;
        if (!xml_is(value, "utf-8") && !xml_is(value, "UTF-8"))
            return 0;
    }
    if (i < e.count && xml_is(e.attr[i].name, "standalone")) {
        XmlSlice value = e.attr[i++].value;
        if (!xml_is(value, "yes") && !xml_is(value, "no"))
            return 0;
    }
    return i == e.count;
}
#include "appsettings.h"
static int xml_profile(const u8 *data, unsigned n) {
    if (n > 65536)
        return -1;
    for (unsigned i = 0; i < n;) {
        unsigned used;
        u32 c = decode_utf8(data + i, n - i, &used);
        if (c == ~0u || c == 0xfffe || c == 0xffff || (c < 32 && c != 9 && c != 10 && c != 13))
            return -1;
        i += used;
    }
    XmlSlice s = {data, n};
    xml_eat(&s, "\xef\xbb\xbf");
    if (xml_eat(&s, "<?xml") && !xml_decl(&s))
        return -1;
    ManifestPolicy parsed = {0};
    int profile = LegacyApps, root = 0;
    XmlElement stack[XmlDepth];
    unsigned depth = 0;
    while (s.n) {
        xml_space(&s);
        if (!s.n)
            break;
        if (xml_eat(&s, "<!--")) {
            while (s.n && !xml_eat(&s, "--")) {
                s.p++;
                s.n--;
            }
            if (!xml_eat(&s, ">"))
                return -1;
        } else if (xml_eat(&s, "</")) {
            XmlSlice end;
            if (!depth || !xml_name(&s, &end) || !xml_match(end, stack[--depth].name) ||
                !xml_required(stack + depth))
                return -1;
            xml_space(&s);
            if (!xml_eat(&s, ">"))
                return -1;
        } else if (xml_eat(&s, "<")) {
            if (depth == XmlDepth || (!depth && root))
                return -1;
            XmlElement *e = stack + depth;
            int empty;
            e->count = e->children = 0;
            if (!xml_name(&s, &e->name) || !xml_attributes(&s, e, 0, &empty))
                return -1;
            e->kind = xml_kind(stack, depth);
            if (!e->kind || !xml_allowed(e))
                return -1;
            if (!depth)
                root = 1;
            else {
                unsigned bit = 1u << e->kind;
                if (e->kind != SupportedOS && e->kind != MaxTested &&
                    e->kind != WindowsSettings && (stack[depth - 1].children & bit))
                    return -1;
                stack[depth - 1].children |= bit;
            }
            if (e->kind == SupportedOS) {
                int mode = xml_os(xml_attr(e, "Id"));
                if (mode < 0)
                    return -1;
                if (mode > profile)
                    profile = mode;
            }
            if (e->kind == MaxTested && !xml_tested(&parsed, xml_attr(e, "Id")))
                return -1;
            if (e->kind == DependencyIdentity) {
                if (!xml_controls(e))
                    return -1;
                parsed.common_controls = 6;
            }
            if (e->kind == DpiAware || e->kind == DpiAwareness) {
                unsigned bytes = 0;
                while (bytes < s.n && s.p[bytes] != '<')
                    bytes++;
                if (empty || !xml_dpi(&parsed, (XmlSlice){s.p, bytes}, e->kind == DpiAware))
                    return -1;
                s.p += bytes;
                s.n -= bytes;
            }
            if (empty && !xml_required(e))
                return -1;
            depth += !empty;
        } else {
            if (!depth || stack[depth - 1].kind != Description || *s.p == '&' || xml_eat(&s, "]]>"))
                return -1;
            s.p++;
            s.n--;
        }
    }
    if (!root || depth)
        return -1;
    app_policy = parsed;
    return profile;
}
