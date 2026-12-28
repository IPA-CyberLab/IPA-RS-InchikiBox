// A process-local, non-elevated primary token. The broker checks all
// token handles and rights. No guest identifier grants Linux authority.
static const unsigned token_groups[] = {1, 2, 11, 28, 67};
enum { Memberships = sizeof token_groups / sizeof token_groups[0] };
static int token_member(const GuestSid *requested) {
    GuestSid sid;
    for (unsigned i = 0; i < Memberships; i++) {
        if (token_groups[i] == 67)
            continue; // mandatory label, not a group grant
        if (sid_known(token_groups[i], 0, &sid) && sid_equal(&sid, requested))
            return 1;
    }
    return 0;
}
static int token_access(u64 handle, unsigned rights) {
    Message m = {.op = ProcessInfo, .a = CheckPrimaryToken, .value = handle, .b = rights};
    return rpc(&m) != 0;
}
// The LUID is local to this guest. Recognizing a privilege name does
// not bestow it. Only the file traversal bit is initially assigned.
static const u16 *const privilege_names[] = {
    u"SeChangeNotifyPrivilege",  u"SeShutdownPrivilege",     u"SeTimeZonePrivilege",
    u"SeBackupPrivilege",        u"SeRestorePrivilege",      u"SeSecurityPrivilege",
    u"SeTakeOwnershipPrivilege", u"SeCreateGlobalPrivilege", u"SeIncreaseWorkingSetPrivilege",
    u"SeLoadDriverPrivilege",    u"SeSystemtimePrivilege",   u"SeImpersonatePrivilege"};
enum {
    PrivilegeBase = 0x4900,
    TraverseLuid = PrivilegeBase,
    PrivilegeNames = sizeof privilege_names / sizeof privilege_names[0]
};
static struct {
    unsigned assigned, enabled, changes;
} primary_privilege = {.assigned = 1, .enabled = 1};
static u32 privilege_attributes(void) {
    return primary_privilege.enabled ? 3 : 1;
}
static u64 privilege_lookup(int by_name, const u64 *a) {
    u16 input[128], host[StationLength + 1];
    unsigned bytes;
    u64 p = a[0];
    if (p) {
        if (!guest_text(&p, 1, (u8 *)input, sizeof input, &bytes))
            return 0;
        station_name(host);
        if (!account_local(input, bytes / 2, host))
            return error(50);
    }
    if (!a[1])
        return error(87);
    if (by_name) {
        if (!a[2])
            return error(87);
        p = a[1];
        if (!guest_text(&p, 1, (u8 *)input, sizeof input, &bytes))
            return 0;
        for (unsigned i = 0; i < PrivilegeNames; i++)
            if (account_equal(input, bytes / 2, privilege_names[i])) {
                save(a[2], 8, PrivilegeBase + i);
                return 1;
            }
        return error(1313);
    }
    u64 index = load(a[1], 8) - PrivilegeBase;
    if (index >= PrivilegeNames)
        return error(1313);
    if (!a[3])
        return error(87);
    unsigned n = account_length(privilege_names[index]);
    if (!a[2] || load(a[3], 4) <= n) {
        save(a[3], 4, n + 1);
        return error(122);
    }
    memcpy(access_at(a[2], 2 * (n + 1), W), privilege_names[index], 2 * (n + 1));
    save(a[3], 4, n);
    return 1;
}
static int token_has_privilege(u64 value) {
    return value == TraverseLuid && primary_privilege.assigned && primary_privilege.enabled;
}
static u64 token_adjust(const u64 *a) {
    if (!token_access(a[0], TokenAdjust | (a[4] ? TokenQuery : 0)))
        return 0;
    unsigned before = privilege_attributes(), next = primary_privilege.enabled;
    int remove = 0, seen = 0, missing = 0;
    if ((u32)a[1])
        next = 0;
    else {
        if (!a[2])
            return error(87);
        u32 n = load(a[2], 4);
        if (n > 64)
            return error(50);
        const u8 *in = access_at(a[2], 4 + 12 * n, R);
        for (unsigned i = 0; i < n; i++) {
            const u8 *item = in + 4 + 12 * i;
            u64 luid = decode(item, 8);
            unsigned flags = decode(item + 8, 4);
            if (flags & ~7u)
                return error(87);
            if (luid != TraverseLuid || !primary_privilege.assigned) {
                missing = 1;
                continue;
            }
            if (seen++)
                return error(87);
            remove = !!(flags & 4);
            next = !remove && !!(flags & 2);
        }
    }
    int changed = next != primary_privilege.enabled;
    if (a[4]) {
        if (!a[5])
            return error(87);
        // Removed privileges are deliberately absent from PreviousState.
        unsigned count = changed && !remove, need = 4 + 12 * count;
        save(a[5], 4, need);
        if ((u32)a[3] < need)
            return error(122);
        u8 *prior = access_at(a[4], need, W);
        encode(prior, 4, count);
        if (count) {
            encode(prior + 4, 8, TraverseLuid);
            encode(prior + 12, 4, before);
        }
    }
    if (remove || changed)
        primary_privilege.changes++;
    if (remove)
        primary_privilege.assigned = 0;
    primary_privilege.enabled = next;
    last_error = missing ? 1300 : 0;
    return 1;
}
static u64 privilege_check(const u64 *a) {
    if (!token_access(a[0], TokenQuery))
        return 0;
    if (!a[1] || !a[2])
        return error(87);
    u32 n = load(a[1], 4);
    if (!n || n > 64)
        return error(87);
    access_at(a[1], 8 + 12 * n, R);
    u8 *set = access_at(a[1], 8 + 12 * n, W);
    access_at(a[2], 4, W);
    unsigned all = decode(set + 4, 4), found = 0;
    if (all > 1)
        return error(87);
    for (unsigned i = 0; i < n; i++) {
        u8 *item = set + 8 + 12 * i;
        int used = token_has_privilege(decode(item, 8));
        encode(item + 8, 4, (decode(item + 8, 4) & 0x7fffffffu) | (used ? 0x80000000u : 0));
        found += used;
    }
    save(a[2], 4, all ? found == n : found != 0);
    return 1;
}
// These offsets are Win64 (including Windows on Arm). Guest pointers
// always refer to the caller's buffer, never to interpreter scratch space.
static unsigned token_sid(u8 *out, unsigned capacity, u64 base, unsigned offset, unsigned start,
                          unsigned kind, unsigned attrs) {
    GuestSid sid;
    if (!sid_known(kind, 0, &sid) || start > capacity || sid_size(&sid) > capacity - start)
        return 0;
    encode(out + offset, 8, base + start);
    if (attrs)
        encode(out + offset + 8, 4, attrs);
    memcpy(out + start, sid.data, sid_size(&sid));
    return start + sid_size(&sid);
}
static u64 token_information(const u64 *a) {
    if (!token_access(a[0], TokenQuery))
        return 0;
    if (!a[4])
        return error(87);
    u8 out[512] = {0};
    u64 base = a[2];
    unsigned n = 4;
    switch ((u32)a[1]) {
    case 1: // TokenUser
        n = token_sid(out, sizeof out, base, 0, 16, 39, 0);
        break;
    case 2: // TokenGroups
        n = 8 + 16 * Memberships;
        encode(out, 4, Memberships);
        for (unsigned i = 0; i < Memberships && n; i++)
            n = token_sid(out, sizeof out, base, 8 + 16 * i, n, token_groups[i],
                          token_groups[i] == 67 ? 0x60 : 7);
        break;
    case 3: // TokenPrivileges
        if (primary_privilege.assigned) {
            n = 16;
            encode(out, 4, 1);
            encode(out + 4, 8, TraverseLuid);
            encode(out + 12, 4, privilege_attributes());
        }
        break;
    case 4:
    case 5: // owner, primary group
        n = token_sid(out, sizeof out, base, 0, 8, (u32)a[1] == 4 ? 39 : 28, 0);
        break;
    case 8: // TokenPrimary
        encode(out, 4, 1);
        break;
    case 9: // A primary token has no impersonation level.
        return error(1349);
    case 10: // TOKEN_STATISTICS, no dynamic discretionary ACL
        n = 56;
        encode(out, 8, 0x10000u + process_id);
        encode(out + 8, 8, volume_serial);
        encode(out + 16, 8, 0x7ffffffffffffffful);
        encode(out + 24, 4, 1);
        encode(out + 36, 4, Memberships);
        encode(out + 40, 4, primary_privilege.assigned);
        encode(out + 48, 8, 0x10000u + process_id + ((u64)primary_privilege.changes << 32));
        break;
    case 11: // empty restricting SID array
        n = 8;
        break;
    case 12: // only the interactive session has this profile
    case 18: // TokenElevationTypeDefault, no linked token
        encode(out, 4, 1);
        break;
    case 20: {
        GuestSid admins;
        if (!sid_known(26, 0, &admins))
            return error(50);
        encode(out, 4, token_member(&admins));
        break;
    }
    case 25:
        n = token_sid(out, sizeof out, base, 0, 16, 67, 0x60);
        break;
    default:
        return error(50);
    }
    if (!n)
        return error(50);
    save(a[4], 4, n);
    if (!base || (u32)a[3] < n)
        return error(122);
    memcpy(access_at(base, n, W), out, n);
    return 1;
}
static u64 token_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiOpenProcessToken: {
        if (!a[2])
            return error(87);
        access_at(a[2], 8, W);
        Message m = {.op = ProcessInfo, .a = OpenPrimaryToken, .b = (u32)a[1], .value = a[0]};
        if (!rpc(&m))
            return 0;
        save(a[2], 8, m.value);
        return 1;
    }
    case ApiGetTokenInformation:
        return token_information(a);
    case ApiCheckTokenMembership: {
        if (a[0])
            return token_access(a[0], TokenQuery) ? error(1349) : 0;
        if (service_mode && (process_id != 4 || boot_service))
            return error(50);
        if (!a[2])
            return error(87);
        GuestSid sid;
        if (!sid_fetch(a[1], &sid))
            return error(1337);
        save(a[2], 4, token_member(&sid));
        return 1;
    }
    case ApiLookupPrivilegeValueW:
    case ApiLookupPrivilegeNameW:
        return privilege_lookup(id == ApiLookupPrivilegeValueW, a);
    case ApiAdjustTokenPrivileges:
        return token_adjust(a);
    case ApiPrivilegeCheck:
        return privilege_check(a);
    default:
        return error(50);
    }
}
