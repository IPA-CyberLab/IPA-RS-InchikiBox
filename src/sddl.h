// Restricted SDDL revision 1. Parsing is bounded by the input, the
// private output buffer and the number of entries. Conditions and GUIDs
// are rejected instead of authorizing a broader operation.
enum { SddlUnits = 4096, SddlBytes = 16384 };
typedef struct {
    const char *name;
    u32 mask;
} SddlCode;
static const SddlCode sddl_rights[] = {{"FA", 0x1f01ff},   {"FR", 0x120089},
                                       {"FW", 0x120116},   {"FX", 0x1200a0},
                                       {"KA", 0xf003f},    {"KR", 0x20019},
                                       {"KW", 0x20006},    {"KX", 0x20019},
                                       {"GA", 0x10000000}, {"GX", 0x20000000},
                                       {"GW", 0x40000000}, {"GR", 0x80000000},
                                       {"SD", 0x10000},    {"RC", 0x20000},
                                       {"WD", 0x40000},    {"WO", 0x80000},
                                       {"CC", 1},          {"DC", 2},
                                       {"LC", 4},          {"SW", 8},
                                       {"RP", 16},         {"WP", 32},
                                       {"DT", 64},         {"LO", 128},
                                       {"CR", 256},        {0, 0}};
static const SddlCode sddl_mandatory[] = {{"NW", 1}, {"NR", 2}, {"NX", 4}, {0, 0}};
static const SddlCode sddl_flags[] = {{"OI", 1},  {"CI", 2},  {"NP", 4},   {"IO", 8},
                                      {"ID", 16}, {"SA", 64}, {"FA", 128}, {0, 0}};
static const char *const sddl_sections[] = {"O:", "G:", "S:", "D:"};
static int sddl_match(const u16 *s, unsigned n, const char *key) {
    for (unsigned i = 0; i < n; i++)
        if (!key[i] || s[i] != (u8)key[i])
            return 0;
    return !key[n];
}
static int sddl_codes(const u16 *s, unsigned n, const SddlCode *table, u32 *result) {
    if (n & 1)
        return 0;
    *result = 0;
    for (unsigned i = 0; i < n; i += 2) {
        const SddlCode *c = table;
        while (c->name && !sddl_match(s + i, 2, c->name))
            c++;
        if (!c->name)
            return 0;
        *result |= c->mask;
    }
    return 1;
}
static int sddl_mask(const u16 *s, unsigned n, int mandatory, u32 *result) {
    if (n >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        if (n == 2 || n > 10)
            return 0;
        *result = 0;
        for (unsigned i = 2; i < n; i++) {
            unsigned c = s[i], v = c >= '0' && c <= '9'   ? c - '0'
                                   : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                   : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                          : 16;
            if (v > 15)
                return 0;
            *result = *result * 16 + v;
        }
        return 1;
    }
    return sddl_codes(s, n, mandatory ? sddl_mandatory : sddl_rights, result);
}
typedef struct {
    u8 bytes[SddlBytes];
    unsigned used, control;
} SddlBuffer;
static u32 sddl_ace(SddlBuffer *out, unsigned field, const u16 *text, unsigned n) {
    const u16 *part[6];
    unsigned size[6], start = 0, k = 0;
    for (unsigned i = 0; i <= n; i++) {
        if (i < n && text[i] != ';')
            continue;
        if (k == 6)
            return 50;
        part[k] = text + start;
        size[k++] = i - start;
        start = i + 1;
    }
    if (k != 6)
        return AclInvalid;
    if (size[3] || size[4])
        return 50;
    unsigned kind;
    if (sddl_match(part[0], size[0], "A"))
        kind = 0;
    else if (sddl_match(part[0], size[0], "D"))
        kind = 1;
    else if (sddl_match(part[0], size[0], "AU"))
        kind = 2;
    else if (sddl_match(part[0], size[0], "ML"))
        kind = 17;
    else
        return 50;
    u32 flags, mask;
    if ((kind >= 2) != (field == SdSacl))
        return AclInvalid;
    if (!sddl_codes(part[1], size[1], sddl_flags, &flags) || (kind != 2 && (flags & 0xc0)))
        return AclInvalid;
    if (!sddl_mask(part[2], size[2], kind == 17, &mask))
        return AclInvalid;
    GuestSid sid;
    if (!sid_parse(part[5], size[5], &sid))
        return SidInvalid;
    if (kind == 17 && (sid_authority(&sid) != 16 || sid.data[1] != 1 || (mask & ~7u)))
        return AclInvalid;
    unsigned bytes = sid_size(&sid) + 8;
    if (bytes > SddlBytes - out->used)
        return 50;
    u8 *b = out->bytes + out->used;
    encode(b, 4, kind | (flags << 8) | (bytes << 16));
    encode(b + 4, 4, mask);
    memcpy(b + 8, sid.data, bytes - 8);
    out->used += bytes;
    return 0;
}
static u32 sddl_acl(SddlBuffer *out, unsigned field, const u16 *s, unsigned n) {
    unsigned i = 0, factor = field == SdDacl ? 1 : 2, flags = 0;
    while (i < n && s[i] != '(') {
        unsigned bit;
        if (s[i] == 'P') {
            bit = 0x1000;
            i++;
        } else if (i + 2 <= n && sddl_match(s + i, 2, "AR")) {
            bit = 0x100;
            i += 2;
        } else if (i + 2 <= n && sddl_match(s + i, 2, "AI")) {
            bit = 0x400;
            i += 2;
        } else if (sddl_match(s + i, n - i, "NO_ACCESS_CONTROL")) {
            out->control |= flags * factor | sd_present[field];
            return 0;
        } else
            return DescriptorInvalid;
        if (flags & bit)
            return DescriptorInvalid;
        flags |= bit;
    }
    out->control |= flags * factor | sd_present[field];
    if (SddlBytes - out->used < 8)
        return 50;
    unsigned base = out->used, count = 0;
    encode(out->bytes + 4 * (field + 1), 4, base);
    out->used += 8;
    while (i < n) {
        if (s[i++] != '(')
            return AclInvalid;
        unsigned start = i;
        while (i < n && s[i] != ')')
            i++;
        if (i == n)
            return AclInvalid;
        if (++count > ExplicitLimit)
            return 50;
        u32 status = sddl_ace(out, field, s + start, i - start);
        if (status)
            return status;
        i++;
    }
    encode(out->bytes + base, 8, 2u | ((out->used - base) << 16) | ((u64)count << 32));
    return 0;
}
static int sddl_tag(const u16 *s, unsigned left) {
    if (left < 2 || s[1] != ':')
        return -1;
    for (unsigned i = 0; i < SdParts; i++)
        if (s[0] == sddl_sections[i][0])
            return i;
    return -1;
}
// Compile a literal MSI SDDL descriptor without making a guest allocation.
// Serialize just the validated ACLs. No caller address crosses the channel.
static u32 compile_permissions(const u16 *text, unsigned n, int service, u8 *out,
                               unsigned room, unsigned *dacl, unsigned *sacl,
                               unsigned *control) {
    if (!n || n > SddlUnits)
        return DescriptorInvalid;
    SddlBuffer parsed = {.used = SdRelative, .control = SdSelf};
    u32 seen = 0;
    for (unsigned i = 0; i < n;) {
        int field = sddl_tag(text + i, n - i);
        if ((field != SdDacl && field != SdSacl) || (seen & (1u << field)))
            return DescriptorInvalid;
        seen |= 1u << field;
        i += 2;
        unsigned base = i;
        while (i < n && sddl_tag(text + i, n - i) < 0)
            ++i;
        u32 error = sddl_acl(&parsed, field, text + base, i - base);
        if (error)
            return error;
    }
    unsigned d = decode(parsed.bytes + 16, 4), s = decode(parsed.bytes + 12, 4);
    // AI records the inheritance model. AR requests a separate update
    // operation, which is not part of a protected create-only assignment.
    *control = service ? 0 : parsed.control & FileDaclAutoInherited;
    unsigned required = SdSelf | 4 | (s ? 16 : 0) | (service ? 0 : FileDaclProtected);
    if (!d || parsed.control != (required | *control) || (!service && s))
        return 50;
    *dacl = decode(parsed.bytes + d + 2, 2);
    *sacl = s ? decode(parsed.bytes + s + 2, 2) : 0;
    if (*dacl + *sacl > room)
        return 112;
    memcpy(out, parsed.bytes + d, *dacl);
    if (s)
        memcpy(out + *dacl, parsed.bytes + s, *sacl);
    return 0;
}
static u64 sddl_parse(const u64 *a) {
    if ((u32)a[1] != 1)
        return error(BadRevision);
    if (!a[0] || !a[2] || security_overlap(a[2], 8, a[3], a[3] ? 4 : 0))
        return error(87);
    u64 p = a[0];
    u16 text[SddlUnits + 1];
    unsigned bytes;
    if (!guest_text(&p, 1, (u8 *)text, 2 * SddlUnits, &bytes))
        return 0;
    unsigned n = bytes / 2, seen = 0;
    if (!n)
        return error(DescriptorInvalid);
    SddlBuffer out = {.used = SdRelative, .control = SdSelf};
    for (unsigned i = 0; i < n;) {
        int field = sddl_tag(text + i, n - i);
        if (field < 0 || (seen & (1u << field)))
            return error(DescriptorInvalid);
        seen |= 1u << field;
        i += 2;
        unsigned start = i;
        while (i < n && sddl_tag(text + i, n - i) < 0)
            i++;
        if (field < SdSacl) {
            GuestSid sid;
            if (!sid_parse(text + start, i - start, &sid))
                return error(SidInvalid);
            if (sid_size(&sid) > SddlBytes - out.used)
                return error(50);
            encode(out.bytes + 4 * (field + 1), 4, out.used);
            memcpy(out.bytes + out.used, sid.data, sid_size(&sid));
            out.used += sid_size(&sid);
        } else {
            u32 status = sddl_acl(&out, field, text + start, i - start);
            if (status)
                return error(status);
        }
    }
    encode(out.bytes, 4, 1u | (out.control << 16));
    if (a[3])
        access_at(a[3], 4, W);
    if (!sid_allocate(out.bytes, out.used, a[2], LocalFixed))
        return 0;
    if (a[3])
        save(a[3], 4, out.used);
    return 1;
}
typedef struct {
    // The visible string and the reported capacity have separate bounds.
    u16 data[SddlUnits + 1];
    unsigned n, entries, padding;
} SddlText;
static int sddl_append(SddlText *out, const char *s) {
    while (*s) {
        if (out->n == SddlUnits)
            return 0;
        out->data[out->n++] = (u8)*s++;
    }
    return 1;
}
static int sddl_sid_text(SddlText *out, const u8 *p, unsigned n) {
    GuestSid sid = {0};
    if (n > sizeof sid.data || !n || sid_extent(p, n) != n)
        return 0;
    memcpy(sid.data, p, n);
    for (unsigned i = 0; i < sizeof sid_aliases / sizeof *sid_aliases; i++) {
        GuestSid known;
        if (sid_known(sid_aliases[i].kind, 0, &known) && sid_equal(&sid, &known))
            return sddl_append(out, sid_aliases[i].alias);
    }
    u16 numeric[192];
    unsigned size = sid_string(&sid, numeric);
    if (size > SddlUnits - out->n)
        return 0;
    memcpy(out->data + out->n, numeric, size * 2);
    out->n += size;
    return 1;
}
static int sddl_emit_codes(SddlText *out, const SddlCode *table, u32 bits) {
    for (const SddlCode *c = table; c->name; c++) {
        if ((bits & c->mask) != c->mask)
            continue;
        if (!sddl_append(out, c->name))
            return 0;
        bits &= ~c->mask;
    }
    return !bits;
}
static int sddl_emit_mask(SddlText *out, u32 mask, int mandatory) {
    if (mandatory)
        return sddl_emit_codes(out, sddl_mandatory, mask);
    for (const SddlCode *c = sddl_rights; c->name; c++) {
        if (c->mask == mask)
            return sddl_append(out, c->name);
    }
    if (mask && !(mask & ~0xf00f01ffu))
        return sddl_emit_codes(out, sddl_rights, mask);
    char hex[11] = {0};
    unsigned i = 10;
    do {
        hex[--i] = "0123456789abcdef"[mask & 15];
        mask >>= 4;
    } while (mask);
    hex[--i] = 'x';
    hex[--i] = '0';
    out->padding += i; // Capacity reserves all eight hexadecimal digits.
    return sddl_append(out, hex + i);
}
static u32 sddl_list_text(SddlText *out, const GuestDescriptor *sd, unsigned field,
                          unsigned selected) {
    unsigned bits = sd->control / (field == SdDacl ? 1 : 2);
    if ((bits & 0x1000) && !sddl_append(out, "P"))
        return 50;
    if ((bits & 0x100) && !sddl_append(out, "AR"))
        return 50;
    if ((bits & 0x400) && !sddl_append(out, "AI"))
        return 50;
    if (!sd->length[field]) {
        out->padding++;
        return sddl_append(out, "NO_ACCESS_CONTROL") ? 0 : 50;
    }
    const u8 *b = security_read(sd->address[field], sd->length[field]);
    unsigned count = decode(b + 4, 2), offset = 8;
    if (count > ExplicitLimit)
        return 50;
    for (unsigned i = 0; i < count; i++) {
        const u8 *ace = b + offset;
        unsigned kind = ace[0], flags = ace[1], size = decode(ace + 2, 2);
        if ((kind >= 2) != (field == SdSacl) || (kind != 2 && (flags & 0xc0)))
            return 50;
        if (field == SdSacl && !(selected & (kind == 17 ? 16u : 8u))) {
            offset += size;
            continue;
        }
        const char *prefix = kind == 0 ? "(A;" : kind == 1 ? "(D;" : kind == 2 ? "(AU;" : "(ML;";
        if (kind == 17 && (ace[9] != 1 || decode(ace + 10, 5) || ace[15] != 16))
            return 50;
        if (!sddl_append(out, prefix) || !sddl_emit_codes(out, sddl_flags, flags) ||
            !sddl_append(out, ";") || !sddl_emit_mask(out, decode(ace + 4, 4), kind == 17) ||
            !sddl_append(out, ";;;") || !sddl_sid_text(out, ace + 8, size - 8) ||
            !sddl_append(out, ")"))
            return 50;
        out->entries++;
        offset += size;
    }
    return 0;
}
static u64 sddl_format(const u64 *a) {
    if ((u32)a[1] != 1)
        return error(BadRevision);
    unsigned selected = (u32)a[2];
    if (!a[3] || !selected || security_overlap(a[3], 8, a[4], a[4] ? 4 : 0))
        return error(87);
    if (selected & ~31u)
        return error(50);
    GuestDescriptor sd;
    u32 status = sd_parse(a[0], &sd);
    if (status)
        return error(status);
    SddlText out = {0};
    static const unsigned fields[] = {SdOwner, SdGroup, SdDacl, SdSacl};
    for (unsigned i = 0; i < SdParts; i++) {
        unsigned field = fields[i];
        if (!(selected & (field == SdSacl ? 24u : (1u << i))))
            continue;
        if (field < SdSacl) {
            if (!sd.length[field])
                continue;
            if (!sddl_append(&out, sddl_sections[field]) ||
                !sddl_sid_text(&out, security_read(sd.address[field], sd.length[field]),
                               sd.length[field]))
                return error(50);
        } else {
            if (!(sd.control & sd_present[field]))
                continue;
            if (!sddl_append(&out, sddl_sections[field]))
                return error(50);
            status = sddl_list_text(&out, &sd, field, selected);
            if (status)
                return error(status);
        }
    }
    if (a[4])
        access_at(a[4], 4, W);
    // Observed counts can equal the visible length (no ACE) or be
    // greater than the terminated length. Always allocate the NUL.
    unsigned reported = out.n + out.entries + out.padding;
    unsigned capacity = reported > out.n ? reported : out.n + 1;
    access_at(a[3], 8, W);
    Block *block = allocate(2 * capacity, LocalFixed);
    if (!block)
        return error(8);
    u8 *result = access_at(block->handle, 2 * capacity, W);
    memcpy(result, out.data, 2 * out.n);
    memset(result + 2 * out.n, 0, 2 * (capacity - out.n));
    save(a[3], 8, block->handle);
    if (a[4])
        save(a[4], 4, reported);
    return 1;
}
static u64 sddl_api(unsigned id, const u64 *a) {
    if (id == ApiConvertStringSecurityDescriptorToSecurityDescriptorW)
        return sddl_parse(a);
    if (id == ApiConvertSecurityDescriptorToStringSecurityDescriptorW)
        return sddl_format(a);
    return error(50);
}
