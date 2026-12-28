// A share is a session-local alias, not a listener or a host path.
// No worker can export a directory on a different broker or volume.
#include "guestnames.h"
enum {
    ShareCreate = 1,
    ShareRemove,
    ShareRead,
    ShareComment,
    ShareLimit = 8,
    MissingShare = 2310,
    MissingDirectory = 2116,
    DuplicateShare = 2118
};
typedef struct {
    Name name, remark, path;
    u64 identity;
} DeskShare;
static DeskShare private_shares[ShareLimit];
static int share_field(Name *out, const u8 *p, int comment) {
    unsigned i = 0;
    while (i < NameUnits) {
        u16 c = decode(p + 2 * i, 2);
        if (!c)
            break;
        if (c < 32 || (c >= 0xd800 && c <= 0xdfff) || c > 0xfffd)
            return 0;
        out->ch[i++] = c;
    }
    if (i == NameUnits || (!comment && (!disk_component(out->ch, i, 0) || out->ch[i - 1] == '$')))
        return 0;
    for (; i < NameUnits; i++)
        if (decode(p + 2 * i, 2))
            return 0;
    return 1;
}
static DeskShare *share_named(const Name *name) {
    for (unsigned i = 0; i < ShareLimit; i++)
        if (private_shares[i].identity && same_disk_name(name, &private_shares[i].name))
            return private_shares + i;
    return 0;
}
static u32 share_request(unsigned owner, Message *m) {
    unsigned op = m->a, n = m->n;
    m->n = 0;
    if (owner >= clients || op < ShareCreate || op > ShareComment || m->inherit || m->value ||
        m->c || (op != ShareRead && m->b) || (op == ShareRead && m->b > 1) ||
        n != (op == ShareCreate    ? ShareBytes
              : op == ShareComment ? 2 * ShareField
                                   : ShareField))
        return 87;
    if ((op != ShareRead || m->b) && !policy_editor(owner))
        return 5;
    DeskShare incoming = {0};
    if (!share_field(&incoming.name, m->data, 0))
        return 123;
    DeskShare *entry = share_named(&incoming.name);
    if (op != ShareCreate && !entry)
        return MissingShare;
    if (op == ShareRead) {
        // Do not include the private path on a name/comment-only query.
        memset(m->data, 0, ShareBytes);
        memcpy(m->data, entry->name.ch, units(&entry->name) * 2);
        memcpy(m->data + ShareField, entry->remark.ch, units(&entry->remark) * 2);
        if (m->b)
            memcpy(m->data + 2 * ShareField, entry->path.ch, units(&entry->path) * 2);
        m->n = ShareBytes;
        return 0;
    }
    if (op == ShareRemove) {
        *entry = (DeskShare){0};
        return 0;
    }
    if (!share_field(&incoming.remark, m->data + ShareField, 1))
        return 87;
    if (op == ShareComment) {
        entry->remark = incoming.remark;
        return 0;
    }
    if (entry)
        return DuplicateShare;
    const u8 *path = m->data + 2 * ShareField;
    unsigned len = 0;
    while (len < ShareField && decode(path + len, 2))
        len += 2;
    if (!disk_name(&incoming.path, path, len, 0))
        return 87;
    for (unsigned i = len; i < ShareField; i++)
        if (path[i])
            return 87;
    MemoryFile *root = find_disk(&incoming.path);
    if (!root || root->pending || !root->directory)
        return MissingDirectory;
    incoming.identity = root->identity;
    if (!incoming.identity)
        return 87;
    for (unsigned i = 0; i < ShareLimit; i++)
        if (!private_shares[i].identity) {
            private_shares[i] = incoming;
            return 0;
        }
    return 8;
}
// Recognize only the session's exact NetBIOS label. Unknown machines,
// named pipes, devices and extended DOS paths keep their earlier handling.
static int local_unc(const u8 *p, unsigned bytes) {
    if (bytes < 2 * (StationLength + 4) || (bytes & 1) || decode(p, 4) != 0x005c005cu ||
        decode(p + 4 + StationLength * 2, 2) != '\\')
        return 0;
    u16 host[StationLength + 1];
    station_name(host);
    for (unsigned i = 0; i < StationLength; i++)
        if (disk_fold(decode(p + 4 + 2 * i, 2)) != disk_fold(host[i]))
            return 0;
    return 1;
}
// The caller immediately performs ordinary OpenDisk in the same broker
// turn. An alias never grants access beyond that of the original path.
static u32 open_unc(Message *m) {
    unsigned n = m->n;
    if (m->value || (m->c & NativeOpen) || n > 520 || !local_unc(m->data, n))
        return 87;
    unsigned begin = 2 * (StationLength + 3), end = begin;
    while (end < n && decode(m->data + end, 2) != '\\')
        end += 2;
    Name alias = {0}, child = {0};
    if (!disk_name(&alias, m->data + begin, end - begin, 0))
        return 123;
    DeskShare *entry = share_named(&alias);
    if (!entry)
        return 67;
    MemoryFile *root = find_disk(&entry->path);
    if (!root || root->pending || !root->directory || root->identity != entry->identity)
        return 3;
    unsigned length = units(&entry->path) * 2;
    if (end == n || end + 2 == n) {
        if (!(m->c & AcceptDirectory))
            return 5;
        m->c |= RequireDirectory;
    } else {
        if (!disk_name(&child, m->data + end + 2, n - end - 2, 0))
            return 123;
        if (length + n - end >= ShareField)
            return 206;
    }
    memcpy(m->data, entry->path.ch, length);
    if (child.ch[0]) {
        encode(m->data + length, 2, '\\');
        memcpy(m->data + length + 2, child.ch, n - end - 2);
        length += n - end;
    }
    m->n = length;
    return 0;
}
