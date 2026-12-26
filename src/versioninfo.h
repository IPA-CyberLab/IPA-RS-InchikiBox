// All offsets are relative to the beginning of a VS_VERSION_INFO block.
// wValueLength counts UTF-16 units for strings and bytes for binary values.
typedef struct {
    unsigned end, key, units, value, count, text, children;
} VersionNode;
static int version_node(const u8 *bytes, unsigned pos, unsigned limit, VersionNode *v) {
    if (pos > limit || limit - pos < 8 || (pos & 3))
        return 0;
    unsigned length = decode(bytes + pos, 2);
    if (length < 8 || length > limit - pos)
        return 0;
    v->end = pos + length;
    v->count = decode(bytes + pos + 2, 2);
    v->text = decode(bytes + pos + 4, 2);
    if (v->text > 1)
        return 0;
    v->key = pos + 6;
    unsigned i = v->key;
    while (i + 2 <= v->end && decode(bytes + i, 2))
        i += 2;
    if (i == v->key || i + 2 > v->end)
        return 0;
    v->units = (i - v->key) / 2;
    v->value = (i + 2 + 3) & ~3u;
    unsigned after = v->value + (v->text ? 2 * v->count : v->count);
    if (v->count && after > v->end)
        return 0;
    if (v->text && v->count && decode(bytes + after - 2, 2))
        return 0;
    v->children = (after + 3) & ~3u;
    return 1;
}
static int version_children(const u8 *bytes, const VersionNode *node, unsigned depth) {
    for (unsigned pos = node->children; pos < node->end;) {
        VersionNode child;
        if (depth >= 3 || !version_node(bytes, pos, node->end, &child) ||
            !version_children(bytes, &child, depth + 1))
            return 0;
        pos = (child.end + 3) & ~3u;
    }
    return 1;
}
static int version_root(const u8 *bytes, unsigned size, VersionNode *node) {
    static const char name[] = "VS_VERSION_INFO";
    if (!version_node(bytes, 0, size, node) || node->text || node->count != 52 ||
        node->units != sizeof name - 1 || decode(bytes + node->value, 4) != 0xfeef04bd)
        return 0;
    for (unsigned i = 0; i < node->units; i++)
        if (decode(bytes + node->key + i * 2, 2) != (unsigned)name[i])
            return 0;
    return version_children(bytes, node, 0);
}
static int version_lookup(const u8 *bytes, VersionNode *node, const u16 *path, unsigned length) {
    unsigned at = 0;
    while (at < length) {
        if (path[at] == '\\') {
            at++;
            continue;
        }
        unsigned start = at;
        while (at < length && path[at] != '\\')
            at++;
        unsigned pos = node->children;
        for (;;) {
            VersionNode child;
            if (!version_node(bytes, pos, node->end, &child))
                return 0;
            unsigned i = 0;
            if (child.units == at - start) {
                while (i < child.units && fold_path(decode(bytes + child.key + i * 2, 2)) ==
                                              fold_path(path[start + i]))
                    i++;
                if (i == child.units) {
                    *node = child;
                    break;
                }
            }
            pos = (child.end + 3) & ~3u;
        }
    }
    return 1;
}
