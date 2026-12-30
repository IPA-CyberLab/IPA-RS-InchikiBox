// A scoped volume may carry a dedicated user-mode service. This is
// configuration only: neither process IDs, handles, running status nor
// authority to open or execute an image survive the broker lifetime.
#include "scacl.h"
typedef struct {
    Name name, display, image, description, command;
    u16 dependencies[NameUnits];
    unsigned dependency_units;
    unsigned start, error, bound;
    ScProtection protection;
} ScRecord;
static ScRecord saved_service;
// Populated from the launcher's selected worker only, never from disk.
static Name approved_service_args;
// Boot and system start are reserved for drivers. A disabled service
// may be inspected and re-enabled, but cannot be started.
static int sc_start_kind(u32 start) {
    return start == 2 || start == 3 || start == 4;
}
enum { ScRecordHeader = 20, ScRecordBytes = ScRecordHeader + 10 + 12 * NameUnits + ScAclBytes };
static const u8 sc_marker[8] = {'I', 'B', 'S', 'V', 'C', 0, 0, 1};
static int sc_display_name(Name *out, const u8 *p, unsigned bytes) {
    if (!bytes || (bytes & 1) || bytes >= NameUnits * 2)
        return 0;
    for (unsigned i = 0; i < bytes; i += 2) {
        unsigned c = decode(p + i, 2);
        if (c < 32 || c == 127 || (c >= 0xd800 && c < 0xe000))
            return 0;
        out->ch[i / 2] = c;
    }
    out->ch[bytes / 2] = 0;
    return 1;
}
// State and IPC carry exactly one bounded MULTI_SZ. Accept ordinary
// service names only, no load-order groups or empty interior members.
enum { ScDependencies = 4, ScPanel = 0x2000, ScRights = 0x4000, ScExtra = 0x8000 };
// Only in a PrepareArchive message. Never valid as a saved start type.
enum { ScImageArgs = 0x0800, ScStartArgs = 0x1000 };
static unsigned decode_dependencies(ScRecord *r, const u8 *p, unsigned bytes) {
    if (bytes < 6 || bytes > sizeof r->dependencies || (bytes & 1) ||
        decode(p + bytes - 2, 2))
        return 13;
    Name names[ScDependencies] = {0};
    unsigned count = 0, at = 0;
    while (at < bytes - 2) {
        if (count == ScDependencies || decode(p + at, 2) == '+')
            return 50;
        unsigned end = at;
        while (end < bytes - 2 && decode(p + end, 2))
            end += 2;
        if (end == at || end == bytes - 2 || !parse_units(names + count, p + at, end - at, 0))
            return 13;
        if (name_equal_folded(&r->name, names + count))
            return 1059;
        for (unsigned i = 0; i < count; i++)
            if (name_equal_folded(names + i, names + count))
                return 13;
        count++;
        at = end + 2;
    }
    memcpy(r->dependencies, p, bytes);
    r->dependency_units = bytes / 2;
    return 0;
}
static unsigned save_service_record(u8 *p, unsigned pos) {
    ScRecord *r = &saved_service;
    if (!r->name.ch[0])
        return pos;
    if (!state_scope[0] || pos > state_room() - ScRecordBytes)
        fail("service record outside scoped volume", pos);
    u8 *h = p + pos;
    memcpy(h, sc_marker, 8);
    encode(h + 8, 2, r->start);
    encode(h + 10, 2, r->error);
    encode(h + 18, 2, r->bound);
    pos += ScRecordHeader;
    // Keep versions 1 and 2 canonical for records without dependencies.
    unsigned description = units(&r->description) * 2;
    unsigned deps = r->dependency_units * 2;
    unsigned command = units(&r->command) * 2;
    if (command) {
        if (!r->bound || command >= 2 * NameUnits)
            fail("invalid service command length", command);
        command += 2;
    }
    const ScProtection *acl = &r->protection;
    unsigned rights = acl->dacl + acl->sacl;
    if (rights && (!r->bound || !sc_acl_valid(acl->data, acl->dacl, acl->sacl)))
        fail("invalid service protection", pos);
    if (description || deps || rights || command) {
        if (description >= 2 * NameUnits)
            fail("invalid service description length", description);
        // Count the final zero. A shortened field must not reinterpret
        // a suffix of the description as the next volume record.
        if (description)
            description += 2;
        h[7] = command ? 5 : rights ? 4 : deps ? 3 : 2;
        encode(p + pos, 2, description);
        pos += 2;
        if (deps || rights || command) {
            if (!r->bound || r->dependency_units > NameUnits)
                fail("invalid service dependency length", deps);
            encode(p + pos, 2, deps);
            pos += 2;
            if (rights || command) {
                encode(p + pos, 2, acl->dacl);
                encode(p + pos + 2, 2, acl->sacl);
                pos += 4;
                if (command) {
                    encode(p + pos, 2, command);
                    pos += 2;
                }
            }
        }
    }
    const Name *field[] = {&r->name, &r->display, &r->image};
    for (unsigned i = 0; i < 3; i++) {
        unsigned n = units(field[i]) * 2;
        if (!n || n >= 2 * NameUnits)
            fail("invalid service field", i);
        encode(h + 12 + i * 2, 2, n);
        memcpy(p + pos, field[i]->ch, n);
        pos += n;
    }
    if (description)
        memcpy(p + pos, r->description.ch, description);
    if (deps)
        memcpy(p + pos + description, r->dependencies, deps);
    if (rights)
        memcpy(p + pos + description + deps, acl->data, rights);
    if (command)
        memcpy(p + pos + description + deps + rights, r->command.ch, command);
    return pos + description + deps + rights + command;
}
static unsigned scan_service_record(const u8 *p, unsigned pos, unsigned used) {
    if (pos > used)
        return ~0u;
    if (used - pos < 8 || decode(p + pos, 7) != decode(sc_marker, 7))
        return pos;
    if (!state_scope[0] || used - pos < ScRecordHeader)
        return ~0u;
    const u8 *h = p + pos;
    pos += ScRecordHeader;
    unsigned description = 0, deps = 0, dacl = 0, sacl = 0, command = 0;
    if (h[7] >= 2 && h[7] <= 5) {
        if (used - pos < 2)
            return ~0u;
        description = decode(p + pos, 2);
        if ((description || h[7] == 2) &&
            (description < 4 || (description & 1) || description > 2 * NameUnits))
            return ~0u;
        pos += 2;
        if (h[7] >= 3) {
            if (used - pos < 2)
                return ~0u;
            deps = decode(p + pos, 2);
            if ((!deps && h[7] == 3) || deps > 2 * NameUnits)
                return ~0u;
            pos += 2;
            if (h[7] >= 4) {
                if (used - pos < 4)
                    return ~0u;
                dacl = decode(p + pos, 2);
                sacl = decode(p + pos + 2, 2);
                if ((!dacl && (sacl || h[7] == 4)) || dacl + sacl > ScAclBytes)
                    return ~0u;
                pos += 4;
                if (h[7] == 5) {
                    if (used - pos < 2)
                        return ~0u;
                    command = decode(p + pos, 2);
                    if (command < 4 || (command & 1) || command > 2 * NameUnits)
                        return ~0u;
                    pos += 2;
                }
            }
        }
    } else if (h[7] != 1)
        return ~0u;
    ScRecord r = {.start = decode(h + 8, 2), .error = decode(h + 10, 2)};
    r.bound = decode(h + 18, 2);
    unsigned n = decode(h + 12, 2), d = decode(h + 14, 2), b = decode(h + 16, 2);
    if (!sc_start_kind(r.start) || r.error != 1 || r.bound > 1 ||
        (r.bound && (!archive_capacity || r.start != 2)) ||
        n + d + b + description + deps > used - pos || !parse_units(&r.name, p + pos, n, 0) ||
        !sc_display_name(&r.display, p + pos + n, d) ||
        !disk_name(&r.image, p + pos + n + d, b, 0) ||
        (description && (decode(p + pos + n + d + b + description - 2, 2) ||
                         !sc_display_name(&r.description, p + pos + n + d + b, description - 2))) ||
        (deps && (!r.bound || decode_dependencies(&r, p + pos + n + d + b + description, deps))) ||
        used - pos - n - d - b - description - deps < IdentityHeader)
        return ~0u;
    pos += n + d + b + description + deps;
    if (dacl) {
        if (!r.bound || used - pos < dacl + sacl + IdentityHeader ||
            !sc_acl_valid(p + pos, dacl, sacl))
            return ~0u;
        r.protection.dacl = dacl;
        r.protection.sacl = sacl;
        memcpy(r.protection.data, p + pos, dacl + sacl);
    }
    pos += dacl + sacl;
    if (command &&
        (!r.bound || used - pos < command + IdentityHeader || decode(p + pos + command - 2, 2) ||
         !sc_display_name(&r.command, p + pos, command - 2)))
        return ~0u;
    saved_service = r;
    return pos + command;
}
static unsigned load_service_record(const u8 *p, unsigned pos, unsigned used) {
    unsigned after = scan_service_record(p, pos, used);
    if (after == ~0u)
        fail("invalid service configuration", pos);
    return after;
}
