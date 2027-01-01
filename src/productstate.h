#include "productfields.h"
static const Name product_cache = {u"Installer\\Local.msi"};
static const u8 product_marker[8] = {'I', 'B', 'M', 'S', 'I', 0, 0, 1};
static int product_guid(const Name *value) {
    if (units(value) != 38 || value->ch[0] != '{' || value->ch[37] != '}')
        return 0;
    for (unsigned i = 1; i < 37; i++) {
        unsigned c = value->ch[i];
        if (i == 9 || i == 14 || i == 19 || i == 24) {
            if (c != '-')
                return 0;
        } else if (!(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'F'))
            return 0;
    }
    return 1;
}
#include "productregistry.h"
#include "productlinks.h"
#include "productusage.h"
static void product_encode(u8 *dst, const ProductRecord *record) {
    for (unsigned i = 0; i < ProductFields; i++)
        for (unsigned j = 0; j < NameUnits; j++)
            encode(dst + (i * NameUnits + j) * 2, 2, record->fields[i].ch[j]);
}
static int product_decode(ProductRecord *out, const u8 *src, unsigned bytes) {
    if (bytes != ProductBytes)
        return 0;
    ProductRecord r = {0};
    for (unsigned i = 0; i < ProductFields; i++) {
        Name *field = r.fields + i;
        unsigned done = 0;
        for (unsigned j = 0; j < NameUnits; j++) {
            unsigned c = decode(src + (i * NameUnits + j) * 2, 2);
            if (!c) {
                done = 1;
                continue;
            }
            if (done || c < 32 || c == 127 || (c >= 0xd800 && c < 0xe000))
                return 0;
            field->ch[j] = c;
        }
        if (!done || !field->ch[0] || (i <= ProductPackage && !product_guid(field)))
            return 0;
    }
    u32 version, language;
    if (!product_number(r.fields + ProductVersion, 1, &version) ||
        !product_number(r.fields + ProductLanguage, 0, &language) || !language)
        return 0;
    *out = r;
    return 1;
}
static int product_valid_cache(const MemoryFile *f) {
    return f && !f->directory && f->archive && f->length >= 1536 &&
           f->length <= ProductCacheLimit && !(f->length % 512);
}
// The product path is fixed by the broker. The only optional path in the
// registration must point to an ICO from the same package, under Installer.
static void panel_encode(u8 *out, const ProductRecord *r) {
    encode(out, 4, r->panel);
    for (unsigned i = 0; i < NameUnits; ++i)
        encode(out + 4 + i * 2, 2, r->icon.ch[i]);
}
static int panel_decode(ProductRecord *r, const u8 *in, const MemoryFile *cache, unsigned first,
                        u64 time) {
    unsigned flags = decode(in, 4);
    if (!(flags & ArpVisible) || (flags & ~(ArpVisible | ArpNoModify | ArpNoRepair | ArpNoRemove)) ||
        !cache || !cache->archive || cache->archive == 1 || !time || time >= (1ul << 63) - JST_OFFSET)
        return 0;
    unsigned n = 0;
    while (n < NameUnits && decode(in + 4 + n * 2, 2))
        ++n;
    if (n == NameUnits)
        return 0;
    for (unsigned j = n; j < NameUnits; ++j)
        if (decode(in + 4 + j * 2, 2))
            return 0;
    Name path = {0};
    if (n) {
        static const Name installer = {u"Installer"};
        if (!disk_name(&path, in + 4, n * 2, 0) || leaf_index(&path) != units(&installer) + 1 ||
            !disk_prefix(&path, &installer, units(&installer)) || n <= leaf_index(&path) + 4 ||
            path.ch[n - 4] != '.' || disk_fold(path.ch[n - 3]) != 'i' ||
            disk_fold(path.ch[n - 2]) != 'c' || disk_fold(path.ch[n - 1]) != 'o')
            return 0;
        MemoryFile *icon = find_disk(&path);
        if (!icon || icon < files + first || icon->pending || icon->directory || !icon->archive ||
            icon->archive >= cache->archive || icon->length < 22 ||
            icon->length > cache->archive - icon->archive)
            return 0;
    }
    r->icon = path;
    r->panel = flags;
    r->kilobytes = (cache->archive - 2) / 1024 + 1;
    r->installed = time;
    return 1;
}
#include "applicationowners.h"
static unsigned save_product_record(u8 *p, unsigned pos) {
    if (!saved_product.fields[ProductId].ch[0])
        return pos;
    int usage = product_has_usage(&saved_product);
    unsigned extra = product_link_size(&saved_product.links);
    unsigned panel = saved_product.panel ? ArpRecordBytes : 0;
    unsigned owned = application_files.count ? OwnershipBytes : 0;
    if (extra > LinkLimit + LinkHeader ||
        pos > state_room() - 8 - ProductBytes - extra - panel - owned || !archive_capacity ||
        !state_scope[0] || !product_valid_cache(find_disk(&product_cache)))
        fail("product requires scoped package cache", pos);
    memcpy(p + pos, product_marker, 8);
    product_encode(p + pos + 8, &saved_product);
    if (panel) {
        p[pos + 7] = 2;
        panel_encode(p + pos + 8 + ProductBytes, &saved_product);
    }
    if (owned)
        p[pos + 7] += 2;
    if (usage) {
        p[pos + 7] += 4;
        save_product_usage(p + pos + 8, &saved_product);
    }
    pos += 8 + ProductBytes + panel;
    if (owned) {
        save_application_files(p + pos);
        pos += owned;
    }
    product_link_encode(p + pos, &saved_product.links);
    return pos + extra;
}
static unsigned load_product_record(const u8 *p, unsigned pos, unsigned used) {
    if (pos > used)
        fail("short product volume", pos);
    if (used - pos < 8 || decode(p + pos, 7) != decode(product_marker, 7))
        return pos;
    unsigned revision = p[pos + 7];
    if (revision < 1 || revision > 8)
        fail("invalid product revision", revision);
    int usage = revision > 4;
    if (usage)
        revision -= 4;
    if (!archive_capacity || !state_scope[0] || used - pos < 8 + ProductBytes + IdentityHeader ||
        !product_valid_cache(find_disk(&product_cache)))
        fail("invalid product registration", pos);
    u8 fields[ProductBytes], history[ProductUsageBytes];
    memcpy(fields, p + pos + 8, ProductBytes);
    if (usage) {
        for (unsigned j = 0; j < 2; j++) {
            memcpy(history + j * UsagePart, fields + usage_offset(j), UsagePart);
            memset(fields + usage_offset(j), 0, UsagePart);
        }
    }
    if (!product_decode(&saved_product, fields, ProductBytes))
        fail("invalid product fields", pos);
    pos += 8 + ProductBytes;
    if (revision == 2 || revision == 4) {
        const MemoryFile *cache = find_disk(&product_cache);
        if (used - pos < ArpRecordBytes + IdentityHeader ||
            !panel_decode(&saved_product, p + pos, cache, 0, cache->created))
            fail("invalid installed app record", pos);
        pos += ArpRecordBytes;
    }
    if (revision >= 3) {
        if (used - pos < OwnershipBytes + IdentityHeader)
            fail("short application file ownership", pos);
        load_application_files(p + pos);
        pos += OwnershipBytes;
    }
    if (used - pos >= LinkHeader && decode(p + pos, 8) == decode(links_marker, 8)) {
        unsigned n = decode(p + pos + 8, 2) + LinkHeader;
        // A key directory can legitimately disappear after registration.
        // Check its current presence at query time, without losing the volume.
        if (n + IdentityHeader > used - pos ||
            !product_link_decode(&saved_product.links, p + pos, n))
            fail("invalid product component links", pos);
        pos += n;
    }
    if (usage && !load_product_usage(&saved_product, history, sizeof history))
        fail("invalid product feature use", pos);
    return pos;
}
// This is a second condition on a separately approved EXE or DLL. Product records
// alone do not grant execution rights, even if the volume checksum matches.
static int product_executable(const Name *path) {
    if (!saved_product.fields[ProductId].ch[0] || !product_valid_cache(find_disk(&product_cache)))
        return 0;
    const ProductLinks *links = &saved_product.links;
    for (unsigned at = 0; at < links->n;) {
        ProductLink entry;
        if (!product_link_read(links, &at, &entry))
            return 0;
        if (entry.kind == LinkFile && same_disk_name(&entry.name, path)) {
            MemoryFile *file = find_disk(path);
            return file && !file->pending && !file->directory && file->archive && file->length &&
                   !same_disk_name(path, &product_cache);
        }
    }
    return 0;
}
// Only registered keys from the broker's snapshot are considered. Never
// accept a path for this query or persist the current availability of a key.
static int product_presence(u8 *states, const ProductLinks *links) {
    memset(states, 0, LinkStates);
    unsigned index = 0;
    for (unsigned i = 0; i < links->n;) {
        ProductLink entry;
        if (!product_link_read(links, &i, &entry))
            return 0;
        if (!product_component(entry.kind))
            continue;
        if (index == LinkStates)
            return 0;
        if (entry.kind == LinkRegistry) {
            Name path;
            if (!registry || !product_reg_path(&path, entry.root, &entry.name))
                return 0;
            unsigned id = registry_key_at(registry->keys, &path, (entry.root & ~RegKeyOnly) != 1);
            states[index++] = id && !registry->keys[id].deleted &&
                              ((entry.root & RegKeyOnly) || find_value(id, &entry.value)) ? 3 : 2;
            continue;
        }
        MemoryFile *f = find_disk(&entry.name);
        if (!f || f->pending)
            states[index] = 2;
        else if (file_permits(f, ReadMetadata))
            states[index] = (entry.kind == LinkFolder) == !!f->directory ? 3 : 2;
        index++;
    }
    return 1;
}
static void product_request(Message *m) {
    m->value = m->n || m->a > 1 ? 87 : 1605;
    if (!m->n && m->a <= 1 && saved_product.fields[ProductId].ch[0]) {
        product_encode(m->data, &saved_product);
        m->value = 0;
        m->n = ProductBytes;
        if (m->a && saved_product.links.n) {
            if (!product_presence(m->data + m->n, &saved_product.links)) {
                m->value = 1610;
                m->n = 0;
                return;
            }
            m->n += LinkStates;
            product_link_encode(m->data + m->n, &saved_product.links);
            m->n += product_link_size(&saved_product.links);
        }
    } else
        m->n = 0;
}
