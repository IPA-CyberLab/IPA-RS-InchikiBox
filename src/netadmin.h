// Returned buffers are private NetAPI heap blocks. Guest structures embed
// only guest addresses. There is no file server or Linux account lookup.
enum { NetNoGroup = 2220, NetNoUser = 2221, NetLevel = 124, NetMore = 234 };
static u32 net_buffer(unsigned id, const u64 *a) {
    if (id == ApiNetApiBufferAllocate) {
        if (!a[1])
            return 87;
        access_at(a[1], 8, W);
        Block *b = allocate((u32)a[0], NetApiAllocation);
        if (!b)
            return 8;
        save(a[1], 8, b->handle);
        return 0;
    }
    Block *b = by_handle(a[0]);
    if (!b || b->kind != NetApiAllocation)
        return 87;
    if (id == ApiNetApiBufferFree) {
        discard(b);
        return 0;
    }
    if (id == ApiNetApiBufferSize) {
        if (!a[1])
            return 87;
        save(a[1], 4, b->size);
        return 0;
    }
    if (id != ApiNetApiBufferReallocate || !a[2] || security_overlap(a[0], b->span, a[2], 8))
        return 87;
    access_at(a[2], 8, W);
    u64 result = resize_heap(b, (u32)a[1], 0);
    if (!result)
        return 8;
    save(a[2], 8, result);
    return 0;
}
typedef struct {
    u8 bytes[1024];
    unsigned used, fields[16], count;
} NetDraft;
static int net_part(NetDraft *out, unsigned field, const void *data, unsigned n) {
    if (field + 8 > out->used || out->count >= 16 || n > sizeof out->bytes - out->used)
        return 0;
    out->fields[out->count++] = field;
    encode(out->bytes + field, 8, out->used);
    memcpy(out->bytes + out->used, data, n);
    out->used = (out->used + n + 3) & ~3u;
    return 1;
}
static int net_string(NetDraft *out, unsigned field, const u16 *text) {
    return net_part(out, field, text, 2 * (account_length(text) + 1));
}
static u32 net_emit(const NetDraft *out, u64 ptr) {
    if (!ptr)
        return 87;
    access_at(ptr, 8, W);
    Block *b = allocate(out->used, NetApiAllocation);
    if (!b)
        return 8;
    u8 *dest = access_at(b->handle, out->used, W);
    memcpy(dest, out->bytes, out->used);
    for (unsigned i = 0; i < out->count; i++) {
        u8 *slot = dest + out->fields[i];
        encode(slot, 8, b->handle + decode(slot, 8));
    }
    save(ptr, 8, b->handle);
    return 0;
}
static u32 net_local(u64 p) {
    if (!p)
        return 0;
    u16 host[StationLength + 1], name[256];
    unsigned bytes;
    if (!guest_text(&p, 1, (u8 *)name, sizeof name, &bytes))
        return last_error;
    station_name(host);
    return account_local(name, bytes / 2, host) ? 0 : 50;
}
#include "workstation.h"
#include "shareapi.h"
#include "netuser.h"
#include "netgroup.h"
static u32 net_account(u64 p, int group, const GuestAccount **out) {
    if (!p)
        return 87;
    u16 input[256], host[StationLength + 1];
    unsigned bytes;
    if (!guest_text(&p, 1, (u8 *)input, sizeof input, &bytes))
        return last_error;
    station_name(host);
    for (unsigned i = 0; i < AllAccounts; i++) {
        const GuestAccount *r = account_at(i);
        if (!r)
            continue;
        if (r->use == (group ? 4u : 1u) && account_named(r, host, input, bytes / 2)) {
            *out = r;
            return 0;
        }
    }
    return group ? NetNoGroup : NetNoUser;
}
static u32 net_identity(const GuestAccount *r, int group, unsigned level, u64 ptr) {
    NetDraft draft = {0};
    const LocalIdentity *entry = account_data(r);
    const u16 *remark = entry ? entry->remark.ch : u"";
    const u16 *full = entry ? entry->full.ch : r->name;
    u32 flags = entry ? entry->flags : 0x200;
    if (!level)
        draft.used = 8;
    else if (group && level == 1)
        draft.used = 16;
    else if (group)
        return NetLevel;
    else if (level == 1)
        draft.used = 56;
    else if (level == 10 || level == 20)
        draft.used = 32;
    else if (level == 23)
        draft.used = 40;
    else
        return NetLevel;
    if (!net_string(&draft, 0, r->name))
        return 8;
    if (level) {
        if (group) {
            if (!net_string(&draft, 8, remark))
                return 8;
        } else if (level == 1) {
            // Passwords are never present, including on a service query.
            encode(draft.bytes + 20, 4, entry ? 1 : 0); // USER_PRIV_USER or GUEST
            encode(draft.bytes + 40, 4, flags);
            if (!net_string(&draft, 24, u"") || !net_string(&draft, 32, remark) ||
                !net_string(&draft, 48, u""))
                return 8;
        } else if (level == 10) {
            if (!net_string(&draft, 8, remark) || !net_string(&draft, 16, u"") ||
                !net_string(&draft, 24, full))
                return 8;
        } else {
            if (!net_string(&draft, 8, full) || !net_string(&draft, 16, remark))
                return 8;
            encode(draft.bytes + 24, 4, flags);
            GuestSid sid;
            if (!account_sid(r, &sid))
                return 50;
            if (level == 20)
                encode(draft.bytes + 28, 4, sid_at(&sid, sid.data[1] - 1));
            else if (!net_part(&draft, 32, sid.data, sid_size(&sid)))
                return 8;
        }
    }
    return net_emit(&draft, ptr);
}
// Virtual aliases are directory data. They never edit an issued token.
static int net_member(const GuestAccount *user, const GuestAccount *group) {
    const LocalIdentity *row = account_data(group);
    if (row)
        return row->use == 4 && (row->links & alias_bit(user));
    GuestSid sid;
    return user->kind == 39 && sid_known(group->kind, 0, &sid) && token_member(&sid);
}
static int net_member_name(NetDraft *out, unsigned field, const GuestAccount *r, int qualify) {
    if (!qualify)
        return net_string(out, field, r->name);
    u16 station[StationLength + 1], full[256];
    station_name(station);
    const u16 *prefix = r->domain ? r->domain : station;
    unsigned n = account_length(prefix), m = account_length(r->name);
    if (n + 2 + m > 256)
        return 0;
    memcpy(full, prefix, n * 2);
    full[n] = '\\';
    memcpy(full + n + 1, r->name, 2 * (m + 1));
    return net_string(out, field, full);
}
static int net_list_build(NetDraft *out, const GuestAccount **items, unsigned count, int members,
                          unsigned level) {
    unsigned stride = members ? (level == 1 || level == 2 ? 24 : 8) : (level ? 16 : 8);
    *out = (NetDraft){.used = stride * count};
    if (out->used > sizeof out->bytes)
        return 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned field = i * stride;
        const GuestAccount *r = items[i];
        if (members && level != 3) {
            GuestSid sid;
            if (!account_sid(r, &sid) || !net_part(out, field, sid.data, sid_size(&sid)))
                return 0;
            if (!level)
                continue;
            encode(out->bytes + field + 8, 4, r->use);
            field += 16;
        } else if (!members && level)
            encode(out->bytes + field + 8, 4, 7);
        if (!net_member_name(out, field, r, members && level >= 2))
            return 0;
    }
    return 1;
}
static u32 net_groups(unsigned id, const GuestAccount *r, const u64 *a) {
    int local = id == ApiNetUserGetLocalGroups, members = id == ApiNetLocalGroupGetMembers;
    unsigned level = (u32)a[2];
    if (level > (members ? 3u : local ? 0u : 1u))
        return NetLevel;
    if (local && ((u32)a[3] & ~1u))
        return 87;
    u64 ptr = a[3 + local], read = a[5 + local], total = a[6 + local], resume = members ? a[7] : 0;
    unsigned limit = (u32)a[4 + local];
    if (!ptr || !read || !total)
        return 87;
    const GuestAccount *results[AllAccounts];
    unsigned n = 0;
    for (unsigned i = 0; i < AllAccounts; i++) {
        const GuestAccount *other = account_at(i);
        if (!other || other->use != (members ? 1u : local ? 4u : 2u))
            continue;
        if (members ? net_member(other, r) : net_member(r, other))
            results[n++] = other;
    }
    u64 start = resume ? load(resume, 8) : 0;
    if (start > n)
        return 87;
    n -= start;
    NetDraft out = {0};
    unsigned give = n;
    while (give) {
        if (net_list_build(&out, results + start, give, members, level) && out.used <= limit)
            break;
        give--;
    }
    access_at(ptr, 8, W);
    access_at(total, 4, W);
    access_at(read, 4, W);
    if (resume)
        access_at(resume, 8, W);
    if (give) {
        u32 status = net_emit(&out, ptr);
        if (status)
            return status;
    } else
        save(ptr, 8, 0);
    if (resume)
        save(resume, 8, give < n ? start + give : 0);
    save(read, 4, give);
    save(total, 4, n);
    return give < n ? NetMore : 0;
}
static u64 netadmin_api(unsigned id, const u64 *a) {
    if (id >= ApiNetApiBufferAllocate && id <= ApiNetApiBufferReallocate)
        return net_buffer(id, a);
    u32 status = net_local(a[0]);
    if (status)
        return status;
    if (id >= ApiNetShareAdd && id <= ApiNetShareSetInfo)
        return net_share(id, a);
    if (id == ApiNetGetJoinInformation)
        return net_join(a);
    if (id == ApiNetWkstaGetInfo)
        return net_workstation(a);
    if (id == ApiDsGetDcNameW)
        return net_controller(a);
    if (id == ApiNetUserAdd || id == ApiNetUserDel || id == ApiNetUserSetInfo)
        return net_user_edit(id, a);
    if (id >= ApiNetLocalGroupAdd && id <= ApiNetGroupDelUser)
        return net_group_edit(id, a);
    account_snapshot();
    int group = id == ApiNetLocalGroupGetInfo || id == ApiNetLocalGroupGetMembers;
    const GuestAccount *r;
    status = net_account(a[1], group, &r);
    if (status)
        return status;
    if (id == ApiNetUserGetInfo || id == ApiNetLocalGroupGetInfo)
        return net_identity(r, group, (u32)a[2], a[3]);
    if (id == ApiNetLocalGroupGetMembers || id == ApiNetUserGetLocalGroups ||
        id == ApiNetUserGetGroups)
        return net_groups(id, r, a);
    return 50;
}
