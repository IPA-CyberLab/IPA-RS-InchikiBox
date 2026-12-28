// The mutable directory is private to the broker. It contains no
// passwords and cannot issue a login token or change a host account.
#include "accountnames.h"
enum {
    DirectoryList = 1,
    UserCreate,
    UserRemove,
    UserComment,
    UserFull,
    UserFlags,
    UserRename,
    AliasCreate,
    AliasRemove,
    AliasComment,
    AliasRename,
    AliasInsert,
    AliasErase,
    GlobalInsert,
    GlobalErase,
    AliasGuest = 1u << DirectorySlots,
    NotInAlias = 1377,
    InAlias = 1378,
    MissingMember = 1387,
    InvalidMember = 1388,
    GroupMissing = 2220,
    BadUsername = 2202,
    UserMissing = 2221,
    GroupExists = 2223,
    UserExists = 2224,
    DirectoryFirstRid = 1000
};
typedef struct {
    Name label, remark, full;
    u32 rid, use, flags, links;
} LocalIdentity;
static LocalIdentity identities[DirectorySlots];
static u32 next_rid = DirectoryFirstRid, directory_revision = 1;
static unsigned identity_find(const Name *name) {
    for (unsigned i = 0; i < DirectorySlots; i++)
        if (identities[i].rid && name_equal_folded(name, &identities[i].label))
            return i;
    return DirectorySlots;
}
static int identity_label(Name *name, const u8 *field) {
    if (!catalog_field(name, field, 1))
        return 0;
    unsigned n = units(name);
    if (!n || n > 20 || name->ch[0] == ' ' || name->ch[n - 1] == ' ' || name->ch[n - 1] == '.')
        return 0;
    Name checked = {0};
    // A deliberately small unambiguous BMP subset. Disallow qualified,
    // numeric SID and machine-account spellings for new logins.
    // An interior space is valid in e.g. "Domain Users". Keep the
    // path validator strict and validate each non-space span separately.
    for (unsigned i = 0; i < n;) {
        if (name->ch[i] == ' ') {
            i++;
            continue;
        }
        unsigned first = i;
        while (i < n && name->ch[i] != ' ')
            i++;
        if (!parse_units(&checked, field + 2 * first, 2 * (i - first), 0))
            return 0;
    }
    return n < 4 || !((name->ch[0] == 's' || name->ch[0] == 'S') && name->ch[1] == '-' &&
                      name->ch[2] == '1' && name->ch[3] == '-');
}
static u32 reserved_account(const Name *name) {
    for (unsigned i = 0; i < FixedAccounts; i++) {
        Name fixed = {0};
        const u16 *label = account_directory[i].name;
        for (unsigned j = 0; j < NameUnits - 1 && label[j]; j++)
            fixed.ch[j] = label[j];
        if (name_equal_folded(name, &fixed))
            return account_directory[i].use == 4 ? GroupExists : UserExists;
    }
    if (name_equal_folded(name, &(Name){u"Administrator"}) ||
        name_equal_folded(name, &(Name){u"DefaultAccount"}) ||
        name_equal_folded(name, &(Name){u"WDAGUtilityAccount"}))
        return UserExists;
    return 0;
}
static u32 identity_collision(const Name *name, unsigned except) {
    u32 builtin = reserved_account(name);
    if (builtin)
        return builtin;
    unsigned slot = identity_find(name);
    if (slot != DirectorySlots && slot != except)
        return identities[slot].use == 4 ? GroupExists : UserExists;
    return 0;
}
static int disabled_flags(u32 flags) {
    // UF_NORMAL_ACCOUNT | UF_ACCOUNTDISABLE, optionally UF_PASSWD_NOTREQD.
    return (flags & ~0x20u) == 0x202;
}
static void identity_export(u8 *row, const LocalIdentity *s) {
    memcpy(row, s->label.ch, CatalogField);
    memcpy(row + CatalogField, s->remark.ch, CatalogField);
    memcpy(row + 2 * CatalogField, s->full.ch, CatalogField);
    encode(row + 3 * CatalogField, 4, s->rid);
    encode(row + 3 * CatalogField + 4, 4, s->use);
    encode(row + 3 * CatalogField + 8, 4, s->flags);
    encode(row + 3 * CatalogField + 12, 4, s->links);
}
// Each batch refers to slots in one specific snapshot. A stale request
// must never attach the replacement for a deleted principal.
static u32 alias_batch(LocalIdentity *alias, u32 bits, u32 revision, int add) {
    if (!bits || (bits & ~(2u * AliasGuest - 1)) || !revision)
        return 87;
    if (revision != directory_revision)
        return 1237;
    for (unsigned i = 0; i < DirectorySlots; i++) {
        if (!(bits & (1u << i)))
            continue;
        if (!identities[i].rid)
            return MissingMember;
        if (identities[i].use != 1)
            return InvalidMember;
    }
    if (add) {
        if (alias->links & bits)
            return InAlias;
        alias->links |= bits;
    } else {
        if ((alias->links & bits) != bits)
            return NotInAlias;
        alias->links &= ~bits;
    }
    return 0;
}
static u32 identity_request(unsigned owner, Message *m) {
    u32 op = m->a, flags = m->b, n = m->n;
    m->n = 0;
    int batch = op == AliasInsert || op == AliasErase;
    int alias = op >= AliasCreate && op <= AliasErase;
    int global = op == GlobalInsert || op == GlobalErase;
    if (owner >= clients || m->value || m->inherit || (!batch && m->c) || op < DirectoryList ||
        op > GlobalErase)
        return 87;
    if (op == DirectoryList) {
        if (n || flags)
            return 87;
        for (unsigned i = 0; i < DirectorySlots; i++)
            identity_export(m->data + i * DirectoryRowBytes, identities + i);
        m->n = DirectoryBytes;
        m->c = directory_revision;
        return 0;
    }
    if (!policy_editor(owner))
        return 5;
    if (n != ((op == UserRemove || op == UserFlags || op == AliasRemove || batch)
                  ? CatalogField
                  : 2 * CatalogField))
        return 87;
    if (op == UserCreate || op == UserFlags) {
        if (!disabled_flags(flags))
            return 50;
    } else if (flags && !batch)
        return 87;
    Name name = {0}, value = {0};
    if (!identity_label(&name, m->data))
        return BadUsername;
    if (n == 2 * CatalogField) {
        if (op == UserRename || op == AliasRename || global) {
            if (!identity_label(&value, m->data + CatalogField))
                return BadUsername;
        } else if (!catalog_field(&value, m->data + CatalogField, 1))
            return 87;
    }
    // This standalone workstation has local aliases, no global groups.
    // Do not convert a same-named alias into a domain membership.
    if (global) {
        unsigned slot = identity_find(&value);
        if (!name_equal_folded(&value, &(Name){GUEST_LOGIN}) &&
            (slot == DirectorySlots || identities[slot].use != 1))
            return UserMissing;
        return GroupMissing;
    }
    if (directory_revision == ~0u)
        return 8;
    if (op == UserCreate || op == AliasCreate) {
        u32 status = identity_collision(&name, DirectorySlots);
        if (status)
            return status;
        unsigned slot = 0;
        while (slot < DirectorySlots && identities[slot].rid)
            slot++;
        if (slot == DirectorySlots || next_rid == ~0u)
            return 8;
        identities[slot] = (LocalIdentity){.label = name,
                                           .remark = value,
                                           .rid = next_rid++,
                                           .use = alias ? 4 : 1,
                                           .flags = flags};
    } else {
        if (reserved_account(&name))
            return 5;
        unsigned slot = identity_find(&name);
        if (slot == DirectorySlots || identities[slot].use != (alias ? 4u : 1u))
            return alias ? GroupMissing : UserMissing;
        LocalIdentity *current = identities + slot;
        switch (op) {
        case AliasRename:
        case UserRename: {
            u32 status = identity_collision(&value, slot);
            if (status)
                return status;
            current->label = value;
            break;
        }
        case AliasComment:
        case UserComment:
            current->remark = value;
            break;
        case UserFull:
            current->full = value;
            break;
        case UserFlags:
            current->flags = flags;
            break;
        case AliasInsert:
        case AliasErase: {
            u32 status = alias_batch(current, flags, m->c, op == AliasInsert);
            if (status)
                return status;
            break;
        }
        case AliasRemove:
        case UserRemove:
            for (unsigned i = 0; i < DirectorySlots; i++)
                identities[i].links &= ~(1u << slot);
            *current = (LocalIdentity){0};
            break;
        default:
            return 87;
        }
    }
    directory_revision++;
    return 0;
}
_Static_assert(DirectoryBytes <= FileBytes, "bounded identity snapshot");
