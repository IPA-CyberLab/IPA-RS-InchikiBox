// User keys and product-owned machine keys stay private to the broker. No Linux
// configuration files, Windows hive files or process pointers are used.
#include "encoding.h"
#include "pnpfields.h"
enum {
    KeyLimit = 24,
    ValueLimit = 32,
    ValueBytes = 1024,
    ValueWireBudget = ValueLimit * (8 + 2 * NameUnits + ValueBytes),
    NodeRecordHeader = 12,
    KeyBase = 0x50000,
    KeyQuery = 1,
    KeySet = 2,
    KeyCreate = 4,
    KeyEnumerate = 8,
    KeyNotify = 16,
    KeyView64 = 0x100,
    KeyView32 = 0x200,
    KeyNamesChanged = 1,
    KeyValuesChanged = 4,
    KeySummaryBytes = 28,
    KeyAll = 0xf003f
};
#define USER_HIVE 0xffffffff80000001ul
typedef struct {
    Name path;
    u64 written;
    unsigned children, max_child, values, max_name, max_data;
    unsigned refs, deleted, machine;
} RegistryKey;
typedef struct {
    Name name;
    unsigned key, type, size;
    u8 data[ValueBytes];
} RegistryValue;
typedef struct {
    unsigned key, access, filter;
} KeyHandle;
typedef struct {
    // Index zero is the virtual hive, used only as a parent.
    RegistryKey keys[KeyLimit + 1];
    RegistryValue values[ValueLimit];
    PnpFields node;
    KeyHandle opened[Clients][OpenCount];
    unsigned count[Clients];
    u32 tags[Clients][OpenCount];
} Registry;
static Registry *registry;
static void key_retire(unsigned owner, unsigned thread);
static void key_closed(KeyHandle *h);
static void key_departure(unsigned owner);
static void key_changed(const RegistryKey *k, u32 reason);
static u32 key_subscribe(unsigned owner, KeyHandle *h, const Message *m);
static int key_number(u64 h) {
    return number_index(h, KeyBase, KeyTags) < OpenCount;
}
static unsigned key_slot(unsigned owner) {
    if (registry->count[owner] < OpenCount)
        return registry->count[owner];
    for (unsigned i = 0; i < OpenCount; i++)
        if (!registry->opened[owner][i].key && can_reuse(registry->tags[owner][i], KeyTags))
            return i;
    return OpenCount;
}
static unsigned units(const Name *n) {
    unsigned j = 0;
    while (j < NameUnits && n->ch[j])
        j++;
    return j;
}
// The device node is private broker state. Charge actual serialized bytes
// against the same metadata allowance without exposing a registry key or
// reserving a value slot on an existing volume.
static unsigned node_data_bytes(const PnpFields *node) {
    unsigned n = 0;
    for (unsigned i = 0; i < node->count; ++i)
        n += PnpFieldHeader + node->values[i].size;
    return n;
}
static int value_room(const PnpFields *node, const RegistryValue *values,
                      const RegistryValue *replacing, const Name *name, unsigned size) {
    if (!node->count)
        return 1;
    unsigned used = NodeRecordHeader + node_data_bytes(node);
    for (unsigned i = 0; i < ValueLimit; i++) {
        const RegistryValue *v = values + i;
        if (v == replacing)
            used += 8 + 2 * units(name) + size;
        else if (v->key)
            used += 8 + 2 * units(&v->name) + v->size;
    }
    return used <= ValueWireBudget;
}
static int registry_name(Name *name, const u8 *p, unsigned bytes, int path) {
    if ((bytes & 1) || bytes >= 2 * NameUnits || (path && !bytes))
        return 0;
    for (unsigned i = 0; i < bytes / 2; i++) {
        u16 c = p[2 * i] + 256u * p[2 * i + 1];
        if (path && c == '\\') {
            if (!i || name->ch[i - 1] == '\\' || i + 1 == bytes / 2)
                return 0;
        } else if (!((c >= 32 && c <= 126) || (c >= 0x3041 && c <= 0x3096) ||
                     (c >= 0x30a1 && c <= 0x30fe) || (c >= 0x4e00 && c <= 0x9fff)))
            return 0;
        name->ch[i] = c;
    }
    name->ch[bytes / 2] = 0;
    return 1;
}
static unsigned registry_key_at(const RegistryKey *keys, const Name *path, unsigned machine) {
    for (unsigned i = 1; i <= KeyLimit; i++)
        if (keys[i].machine == machine && keys[i].path.ch[0] && name_equal_folded(&keys[i].path, path))
            return i;
    return 0;
}
static unsigned find_key(const Name *path) {
    return registry_key_at(registry->keys, path, 0);
}
static RegistryValue *find_value(unsigned key, const Name *name) {
    for (unsigned i = 0; i < ValueLimit; i++) {
        RegistryValue *v = &registry->values[i];
        if (v->key == key && name_equal_folded(&v->name, name))
            return v;
    }
    return 0;
}
static void close_key(KeyHandle *h) {
    if (h->key > KeyLimit) {
        *h = (KeyHandle){0};
        return;
    }
    if (h->key) {
        key_closed(h);
        RegistryKey *k = &registry->keys[h->key];
        if (!--k->refs && k->deleted)
            *k = (RegistryKey){0};
        h->key = 0;
    }
}
static void registry_release(unsigned owner) {
    if (registry)
        for (unsigned i = 0; i < registry->count[owner]; i++)
            close_key(&registry->opened[owner][i]);
    key_departure(owner);
}
static int subkey(const Name *candidate, const Name *parent) {
    unsigned i = 0;
    while (i < NameUnits && parent->ch[i]) {
        if (fold_ascii_name(candidate->ch[i]) != fold_ascii_name(parent->ch[i]))
            return 0;
        i++;
    }
    return i < NameUnits && candidate->ch[i] == '\\';
}
// Index of the first character of the immediate leaf. A name without a
// separator belongs directly to the virtual HKCU root.
static unsigned key_leaf(const Name *path) {
    unsigned n = units(path);
    while (n && path->ch[n - 1] != '\\')
        n--;
    return n;
}
// The maxima survive shorter replacements until the corresponding set
// becomes empty. Rebuild counts from live entries when loading a snapshot.
static RegistryKey *key_parent(const Name *path) {
    Name parent = *path;
    unsigned leaf = key_leaf(path);
    if (!leaf)
        return &registry->keys[0];
    parent.ch[leaf - 1] = 0;
    return &registry->keys[find_key(&parent)];
}
static RegistryKey *add_child_key(const Name *path) {
    RegistryKey *k = key_parent(path);
    unsigned length = units(path) - key_leaf(path);
    k->children++;
    if (k->max_child < length)
        k->max_child = length;
    return k;
}
static void count_key_value(const RegistryValue *v, int created) {
    RegistryKey *k = &registry->keys[v->key];
    unsigned length = units(&v->name);
    k->values += created;
    if (k->max_name < length)
        k->max_name = length;
    if (k->max_data < v->size)
        k->max_data = v->size;
}
static int direct_key(const RegistryKey *k, const Name *parent, unsigned prefix) {
    return k->path.ch[0] && !k->deleted && key_leaf(&k->path) == prefix &&
           (!prefix || subkey(&k->path, parent));
}
static int earlier_key(const Name *a, const Name *b, unsigned start) {
    for (unsigned i = start; i < NameUnits; i++) {
        unsigned x = fold_ascii_name(a->ch[i]), y = fold_ascii_name(b->ch[i]);
        if (x != y || !x)
            return x < y;
    }
    return 0;
}
// Key slots are reused after deletion. Enumerate by name so that slot
// reuse and loading an older snapshot cannot change the observed order.
static unsigned child_index(unsigned parent, unsigned index) {
    const Name *path = &registry->keys[parent].path;
    unsigned prefix = parent ? units(path) + 1 : 0;
    unsigned ids[KeyLimit], count = 0;
    for (unsigned i = 1; i <= KeyLimit; i++) {
        RegistryKey *k = &registry->keys[i];
        if (k->machine != registry->keys[parent].machine || !direct_key(k, path, prefix))
            continue;
        unsigned position = count++;
        while (position && earlier_key(&k->path, &registry->keys[ids[position - 1]].path, prefix)) {
            ids[position] = ids[position - 1];
            position--;
        }
        ids[position] = i;
    }
    return index < count ? ids[index] : 0;
}
// Little-endian time and counts, then one counted name. All variable
// lengths here are bytes. Only the Win32 wrapper converts to WCHAR units.
static void registry_key_summary(const RegistryKey *k, Message *m) {
    encode(m->data, 8, k->written);
    encode(m->data + 8, 4, k->children);
    encode(m->data + 12, 4, 2 * k->max_child);
    encode(m->data + 16, 4, k->values);
    encode(m->data + 20, 4, 2 * k->max_name);
    encode(m->data + 24, 4, k->max_data);
    m->n = KeySummaryBytes;
    unsigned end = units(&k->path);
    for (unsigned i = key_leaf(&k->path); i < end; i++, m->n += 2)
        encode(m->data + m->n, 2, k->path.ch[i]);
}
static unsigned remove_key(unsigned key) {
    RegistryKey *k = &registry->keys[key];
    for (unsigned i = 1; i <= KeyLimit; i++)
        if (!registry->keys[i].machine && !registry->keys[i].deleted &&
            subkey(&registry->keys[i].path, &k->path))
            return 5;
    RegistryKey *parent = key_parent(&k->path);
    key_changed(k, 0);
    key_changed(parent, KeyNamesChanged);
    parent->written = disk_now;
    if (!--parent->children)
        parent->max_child = 0;
    if (k->refs)
        k->deleted = 1;
    else
        *k = (RegistryKey){0};
    for (unsigned i = 0; i < ValueLimit; i++)
        if (registry->values[i].key == key)
            registry->values[i].key = 0;
    state_dirty = 1;
    return 0;
}
// Shared HKCU keys have a single backing store. Resolve a relative path
// before deciding whether a 32-bit access would need a separate view.
static int redirected_key(const Name *path) {
    static const Name roots[] = {{u"Software\\Classes\\CLSID"},
                                 {u"Software\\Classes\\DirectShow"},
                                 {u"Software\\Classes\\Interface"},
                                 {u"Software\\Classes\\Media Type"},
                                 {u"Software\\Classes\\MediaFoundation"}};
    for (unsigned i = 0; i < sizeof roots / sizeof *roots; i++)
        if (name_equal_folded(path, roots + i) || subkey(path, roots + i))
            return 1;
    return 0;
}
static unsigned change_key(unsigned owner, KeyHandle base, const Name *name, Message *m) {
    Name path = registry->keys[base.key].path;
    unsigned prefix = units(&path), n = units(name);
    if (!n || prefix + !!prefix + n >= NameUnits)
        return 87;
    if (prefix)
        path.ch[prefix++] = '\\';
    for (unsigned i = 0; i <= n; i++)
        path.ch[prefix + i] = name->ch[i];
    unsigned key = find_key(&path);
    if (key && registry->keys[key].deleted)
        return m->op == OpenRelativeKey ? 2 : 1018;
    if (m->op == DeleteKey) {
        if (!key)
            return 2;
        if (!(base.access & KeyCreate))
            return 5;
        return remove_key(key);
    }
    unsigned views = m->a & (KeyView64 | KeyView32);
    if (views == (KeyView64 | KeyView32))
        return 87;
    m->a &= ~(KeyView64 | KeyView32);
    if ((m->a & ~KeyAll) || (views == KeyView32 && redirected_key(&path)))
        return 50;
    unsigned index = key_slot(owner);
    if (index == OpenCount)
        return 4;
    m->c = key ? 2 : 1;
    if (!key) {
        if (m->op != CreateKey && m->op != CreateRelativeKey)
            return 2;
        if (!(base.access & KeyCreate))
            return 5;
        // Preflight the whole path so a full table never leaves a partial key.
        unsigned free = 0, need = 0;
        for (unsigned i = 1; i <= KeyLimit; i++)
            free += !registry->keys[i].path.ch[0];
        for (unsigned pass = 0; pass < 2; pass++) {
            for (unsigned j = prefix; j <= prefix + n; j++) {
                if (path.ch[j] && path.ch[j] != '\\')
                    continue;
                u16 saved = path.ch[j];
                path.ch[j] = 0;
                key = find_key(&path);
                if (key && registry->keys[key].deleted)
                    return 1018;
                if (!key && saved && m->op == CreateRelativeKey)
                    return 3;
                if (!key && !pass && ++need > free)
                    return 8;
                if (!key && pass) {
                    for (key = 1; key <= KeyLimit && registry->keys[key].path.ch[0]; key++) {
                    }
                    if (key > KeyLimit)
                        return 8;
                    registry->keys[key].path = path;
                    registry->keys[key].written = disk_now;
                    RegistryKey *parent = add_child_key(&path);
                    parent->written = disk_now;
                    key_changed(parent, KeyNamesChanged);
                    state_dirty = 1;
                }
                path.ch[j] = saved;
            }
        }
    }
    registry->opened[owner][index] = (KeyHandle){key, m->a, 0};
    registry->keys[key].refs++;
    m->a = issue_number(index, KeyBase, KeyTags, &registry->count[owner], registry->tags[owner]);
    return 0;
}
static int valid_type(unsigned type, unsigned n) {
    if (n > ValueBytes)
        return 0;
    switch (type) {
    case 0:
    case 3:
        return 1; // NONE, BINARY
    case 1:
    case 2:
    case 7:
        return !(n & 1); // SZ, EXPAND_SZ, MULTI_SZ
    case 4:
        return n == 4;
    case 11:
        return n == 8;
    default:
        return 0;
    }
}
// On the wire, return counted UTF-16 followed by the raw value bytes.
// Only this worker's handle table is used. No host pointer crosses the pipe.
static unsigned registry_value_info(const RegistryValue *v, Message *m);
static unsigned registry_info(unsigned key, const Name *name, Message *m) {
    RegistryValue *v = 0;
    if (m->op == ReadValueInfo) {
        v = find_value(key, name);
        if (!v)
            return 2;
    } else {
        unsigned index = m->a;
        for (unsigned i = 0; i < ValueLimit; i++) {
            if (registry->values[i].key != key)
                continue;
            if (index) {
                index--;
                continue;
            }
            v = &registry->values[i];
            break;
        }
        if (!v)
            return 259;
    }
    return registry_value_info(v, m);
}
static unsigned registry_value_info(const RegistryValue *v, Message *m) {
    _Static_assert(2 * NameUnits + ValueBytes <= FileBytes, "registry name and value reply");
    m->b = units(&v->name) * 2;
    for (unsigned i = 0; i < m->b; i += 2) {
        m->data[i] = v->name.ch[i / 2];
        m->data[i + 1] = v->name.ch[i / 2] >> 8;
    }
    memcpy(m->data + m->b, v->data, v->size);
    m->n = m->b + v->size;
    m->a = v->type;
    return 0;
}
static unsigned registry_query(const RegistryValue *v, Message *m) {
    unsigned capacity = m->a;
    m->a = v->type;
    m->b = v->size;
    if (m->c) {
        if (capacity < v->size)
            return 234;
        memcpy(m->data, v->data, v->size);
        m->n = v->size;
    }
    return 0;
}
#include "machinereg.h"
static unsigned registry_operation(unsigned owner, Message *m) {
    u64 handle = m->value;
    unsigned n = m->n;
    m->n = 0;
    KeyHandle base = {0, KeyAll, 0};
    KeyHandle *opened = 0;
    if (handle == CLASSES_HIVE || handle == (u32)CLASSES_HIVE)
        return machine_classes(owner, m, n);
    if (handle == MACHINE_HIVE || handle == (u32)MACHINE_HIVE)
        return machine_operation(owner, (KeyHandle){MachineBase, KeyAll, 0}, m, n);
    if (handle != USER_HIVE && handle != (u32)USER_HIVE) {
        unsigned i = number_index(handle, KeyBase, KeyTags);
        if (i >= registry->count[owner] ||
            tagged_number(i, KeyBase, registry->tags[owner]) != handle)
            return 6;
        KeyHandle *h = &registry->opened[owner][i];
        if (!h->key)
            return 6;
        if (m->op == CloseKey) {
            close_key(h);
            return 0;
        }
        opened = h;
        base = *h;
        if (h->key > KeyLimit)
            return machine_operation(owner, *h, m, n);
        if (registry->keys[h->key].deleted) {
            if (m->op == DeleteOpenKey && !n && (base.access & 0x10000))
                return 0;
            return 1018;
        }
    } else if (m->op == CloseKey)
        return 0; // predefined root is not destroyed
    if (m->op == WatchKey)
        return n ? 87 : key_subscribe(owner, opened, m);
    if (m->op == FlushKey)
        return base.access & KeyQuery ? 0 : 5;
    if (m->op == ReadKeyInfo || m->op == IndexKey) {
        if (n || m->b)
            return 87;
        unsigned key = base.key;
        if (m->op == IndexKey) {
            if (!(base.access & KeyEnumerate))
                return 5;
            key = child_index(key, m->a);
            if (!key)
                return 259;
        } else if (!(base.access & KeyQuery))
            return 5;
        registry_key_summary(&registry->keys[key], m);
        return 0;
    }
    if (m->op == DeleteOpenKey) {
        if (n || !base.key)
            return 87;
        if (!(base.access & 0x10000))
            return 5;
        return remove_key(base.key);
    }
    int path = m->op == CreateRelativeKey || m->op == OpenRelativeKey || m->op == OpenKey ||
               m->op == CreateKey || m->op == DeleteKey;
    Name name = {0};
    if (n > FileBytes || m->b > n || (m->op != SetValue && m->b != n) ||
        !registry_name(&name, m->data, m->b, path))
        return 87;
    if (path)
        return change_key(owner, base, &name, m);
    if (!base.key)
        return 50;
    if (m->op == ReadValueInfo || m->op == IndexValue) {
        if (m->op == IndexValue && n)
            return 87;
        if (!(base.access & KeyQuery))
            return 5;
        return registry_info(base.key, &name, m);
    }
    RegistryValue *v = find_value(base.key, &name);
    if (m->op == QueryValue) {
        if (!(base.access & KeyQuery))
            return 5;
        if (!v)
            return 2;
        return registry_query(v, m);
    }
    if (!(base.access & KeySet))
        return 5;
    if (m->op == DeleteValue) {
        if (!v)
            return 2;
        v->key = 0;
        RegistryKey *k = &registry->keys[base.key];
        if (!--k->values)
            k->max_name = k->max_data = 0;
    } else if (m->op == SetValue) {
        if (!valid_type(m->a, n - m->b))
            return 87;
        if (!v)
            for (unsigned i = 0; i < ValueLimit; i++)
                if (!registry->values[i].key) {
                    v = &registry->values[i];
                    break;
                }
        if (!v)
            return 8;
        if (v->key && v->type == m->a && v->size == n - m->b) {
            unsigned i = 0;
            while (i < v->size && v->data[i] == m->data[m->b + i])
                i++;
            // Rewriting the same value has no externally observable
            // mutation, including no LAST_SET notification.
            if (i == v->size)
                return 0;
        }
        if (!value_room(&registry->node, registry->values, v, v->key ? &v->name : &name, n - m->b))
            return 8;
        int created = !v->key;
        if (created)
            v->name = name;
        v->key = base.key;
        v->type = m->a;
        v->size = n - m->b;
        count_key_value(v, created);
        memcpy(v->data, m->data + m->b, v->size);
    } else
        return 50;
    registry->keys[base.key].written = disk_now;
    key_changed(&registry->keys[base.key], KeyValuesChanged);
    state_dirty = 1;
    return 0;
}
