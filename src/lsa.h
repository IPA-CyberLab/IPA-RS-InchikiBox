// LSA uses NTSTATUS directly. Counted UTF-16 strings are not required
// to end in NUL. Output arrays and their contents share one allocation.
static const u16 *const logon_names[] = {
    u"SeInteractiveLogonRight",       u"SeServiceLogonRight",
    u"SeNetworkLogonRight",           u"SeBatchLogonRight",
    u"SeRemoteInteractiveLogonRight", u"SeDenyInteractiveLogonRight",
    u"SeDenyServiceLogonRight",       u"SeDenyNetworkLogonRight",
    u"SeDenyBatchLogonRight",         u"SeDenyRemoteInteractiveLogonRight"};
_Static_assert(sizeof logon_names / sizeof *logon_names == PolicyLogons &&
                   PolicyLogons + PrivilegeNames == PolicyRights,
               "LSA policy indices");
static const u16 *policy_name(unsigned i) {
    return i < PolicyLogons ? logon_names[i] : privilege_names[i - PolicyLogons];
}
static u32 policy_win_error(u32 status) {
    switch (status) {
    case 0:
        return 0;
    case 0xc0000001u:
        return 31;
    case PolicyInvalid:
        return 87;
    case PolicyNoMemory:
        return 8;
    case PolicyBadHandle:
        return 6;
    case PolicyDenied:
        return 5;
    case PolicyNoRight:
        return 1313;
    case PolicyEnd:
        return 259;
    case PolicyMissing:
        return 2;
    case PolicyBadSid:
        return SidInvalid;
    case PolicyUnsupported:
        return 50;
    case 0xc0000073u:
        return NoSidMapping;
    default:
        return 317;
    }
}
static int policy_unicode(u64 p, u16 *text, unsigned size, unsigned *units) {
    const u8 *s = security_read(p, 16);
    if (!s)
        return 0;
    unsigned bytes = decode(s, 2);
    if (!bytes || (bytes & 1) || bytes > decode(s + 2, 2) || bytes > size)
        return 0;
    const u8 *data = security_read(decode(s + 8, 8), bytes);
    if (!data)
        return 0;
    memcpy(text, data, bytes);
    *units = bytes / 2;
    return 1;
}
static u32 policy_parse_rights(u64 p, unsigned count, u32 *mask) {
    if (!count || count > PolicyRights || !security_read(p, count * 16))
        return PolicyInvalid;
    *mask = 0;
    for (unsigned i = 0; i < count; i++) {
        u16 name[80];
        unsigned n;
        if (!policy_unicode(p + 16 * i, name, sizeof name, &n))
            return PolicyInvalid;
        unsigned k = 0;
        while (k < PolicyRights && !account_equal(name, n, policy_name(k)))
            k++;
        if (k == PolicyRights)
            return PolicyNoRight;
        *mask |= 1u << k;
    }
    return 0;
}
static u32 policy_subject(u64 p, u32 *index) {
    GuestSid requested = {0};
    unsigned n = security_sid(p);
    if (!n)
        return PolicyBadSid;
    memcpy(requested.data, security_read(p, n), n);
    for (unsigned i = 0; i < PolicyUsers; i++) {
        GuestSid sid;
        if (sid_known(policy_kinds[i], 0, &sid) && sid_equal(&requested, &sid)) {
            *index = i;
            return 0;
        }
    }
    return PolicyMissing;
}
static u32 policy_rpc(Message *m) {
    m->op = SecurityPolicy;
    rpc(m);
    return m->a;
}
static u32 policy_open(const u64 *a) {
    if (!a[3])
        return PolicyInvalid;
    if (a[0]) {
        u16 input[128], host[StationLength + 1];
        unsigned n;
        if (!policy_unicode(a[0], input, sizeof input, &n))
            return PolicyInvalid;
        station_name(host);
        if (!account_local(input, n, host))
            return PolicyUnsupported;
    }
    const u8 *attrs = security_read(a[1], 48);
    if (!attrs || (decode(attrs, 4) && decode(attrs, 4) != 48))
        return PolicyInvalid;
    if (decode(attrs + 8, 8) || decode(attrs + 16, 8) || decode(attrs + 24, 4) ||
        decode(attrs + 32, 8) || decode(attrs + 40, 8))
        return PolicyUnsupported;
    access_at(a[3], 8, W);
    Message m = {.a = PolicyOpen, .b = (u32)a[2]};
    u32 status = policy_rpc(&m);
    if (!status)
        save(a[3], 8, m.value);
    return status;
}
static void policy_write_name(u8 *field, u8 *base, u64 guest, unsigned offset, const u16 *name) {
    unsigned bytes = account_length(name) * 2;
    encode(field, 2, bytes);
    encode(field + 2, 2, bytes + 2);
    encode(field + 8, 8, guest + offset);
    memcpy(base + offset, name, bytes + 2);
}
static u32 policy_domain(const u64 *a) {
    if ((u32)a[1] != 5)
        return PolicyUnsupported;
    if (!a[2])
        return PolicyInvalid;
    Message m = {.value = a[0], .a = PolicyInspect};
    u32 status = policy_rpc(&m);
    if (status)
        return status;
    u16 host[StationLength + 1];
    station_name(host);
    GuestSid domain;
    sid_local_domain(&domain);
    access_at(a[2], 8, W);
    unsigned size = 24 + sid_size(&domain) + sizeof host;
    Block *b = allocate(size, PolicyAllocation);
    if (!b)
        return PolicyNoMemory;
    u8 *dst = access_at(b->handle, size, W);
    policy_write_name(dst, dst, b->handle, 24 + sid_size(&domain), host);
    encode(dst + 16, 8, b->handle + 24);
    memcpy(dst + 24, domain.data, sid_size(&domain));
    save(a[2], 8, b->handle);
    return 0;
}
static u32 policy_enum(const u64 *a, int accounts) {
    if (!a[2] || !a[3] || security_overlap(a[2], 8, a[3], 4))
        return PolicyInvalid;
    Message m = {.value = a[0], .a = accounts ? PolicyListAccounts : PolicyListRights};
    u32 status =
        accounts ? (a[1] ? policy_parse_rights(a[1], 1, &m.c) : 0) : policy_subject(a[1], &m.b);
    if (status)
        return status;
    status = policy_rpc(&m);
    if (status)
        return status;
    access_at(a[2], 8, W);
    access_at(a[3], 4, W);
    unsigned limit = accounts ? PolicyUsers : PolicyRights, count = 0, extra = 0;
    GuestSid sid;
    for (unsigned i = 0; i < limit; i++) {
        if (!(m.b & (1u << i)))
            continue;
        if (accounts) {
            if (!sid_known(policy_kinds[i], 0, &sid))
                return PolicyUnsupported;
            extra += sid_size(&sid);
        } else
            extra += 2 * (account_length(policy_name(i)) + 1);
        count++;
    }
    if (!count)
        return PolicyEnd;
    unsigned stride = accounts ? 8 : 16, offset = count * stride, total = offset + extra;
    Block *b = allocate(total, PolicyAllocation);
    if (!b)
        return PolicyNoMemory;
    u8 *dst = access_at(b->handle, total, W), *entry = dst;
    for (unsigned i = 0; i < limit; i++) {
        if (!(m.b & (1u << i)))
            continue;
        if (accounts) {
            sid_known(policy_kinds[i], 0, &sid);
            encode(entry, 8, b->handle + offset);
            memcpy(dst + offset, sid.data, sid_size(&sid));
            offset += sid_size(&sid);
        } else {
            policy_write_name(entry, dst, b->handle, offset, policy_name(i));
            offset += 2 * (account_length(policy_name(i)) + 1);
        }
        entry += stride;
    }
    save(a[2], 8, b->handle);
    save(a[3], 4, count);
    return 0;
}
static u32 policy_edit(const u64 *a, int remove) {
    Message m = {.a = remove ? PolicyRemove : PolicyAdd, .value = a[0]};
    u32 status = policy_subject(a[1], &m.b);
    if (status)
        return status;
    if (!remove || !(u8)a[2]) {
        status = policy_parse_rights(a[2 + remove], (u32)a[3 + remove], &m.c);
        if (status)
            return status;
    }
    return policy_rpc(&m);
}
static u64 policy_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiLsaNtStatusToWinError:
        return policy_win_error(a[0]);
    case ApiLsaOpenPolicy:
        return policy_open(a);
    case ApiLsaClose: {
        Message m = {.value = a[0], .a = PolicyClose};
        return policy_rpc(&m);
    }
    case ApiLsaFreeMemory: {
        Block *b = by_handle(a[0]);
        if (!b || b->kind != PolicyAllocation)
            return PolicyInvalid;
        discard(b);
        return 0;
    }
    case ApiLsaEnumerateAccountsWithUserRight:
    case ApiLsaEnumerateAccountRights:
        return policy_enum(a, id == ApiLsaEnumerateAccountsWithUserRight);
    case ApiLsaAddAccountRights:
    case ApiLsaRemoveAccountRights:
        return policy_edit(a, id == ApiLsaRemoveAccountRights);
    case ApiLsaQueryInformationPolicy:
        return policy_domain(a);
    default:
        return PolicyUnsupported;
    }
}
