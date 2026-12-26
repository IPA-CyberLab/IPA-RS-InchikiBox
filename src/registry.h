// HKEY_CURRENT_USER is a private namespace in the broker. No Linux
// configuration files, Windows hive files or process pointers are used.
enum {
    KeyLimit = 24,
    ValueLimit = 32,
    ValueBytes = 1024,
    KeyBase = 0x50000,
    KeyQuery = 1,
    KeySet = 2,
    KeyCreate = 4,
    KeyAll = 0xf003f
};
#define USER_HIVE 0xffffffff80000001ul
typedef struct {
    Name path;
    unsigned refs, deleted;
} RegistryKey;
typedef struct {
    Name name;
    unsigned key, type, size;
    u8 data[ValueBytes];
} RegistryValue;
typedef struct {
    unsigned key, access;
} KeyHandle;
typedef struct {
    // Index zero is the virtual hive, used only as a parent.
    RegistryKey keys[KeyLimit + 1];
    RegistryValue values[ValueLimit];
    KeyHandle opened[Clients][OpenCount];
    unsigned count[Clients];
} Registry;
static Registry *registry;
static unsigned units(const Name *n) {
    unsigned j = 0;
    while (j < NameUnits && n->ch[j])
        j++;
    return j;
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
static unsigned find_key(const Name *path) {
    for (unsigned i = 1; i <= KeyLimit; i++)
        if (registry->keys[i].path.ch[0] && name_equal_folded(&registry->keys[i].path, path))
            return i;
    return 0;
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
    if (h->key) {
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
static unsigned remove_key(unsigned key) {
    RegistryKey *k = &registry->keys[key];
    for (unsigned i = 1; i <= KeyLimit; i++)
        if (!registry->keys[i].deleted && subkey(&registry->keys[i].path, &k->path))
            return 5;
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
    if (m->a & ~KeyAll)
        return 50;
    if (registry->count[owner] == OpenCount)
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
                    state_dirty = 1;
                }
                path.ch[j] = saved;
            }
        }
    }
    unsigned index = registry->count[owner]++;
    registry->opened[owner][index] = (KeyHandle){key, m->a};
    registry->keys[key].refs++;
    m->a = KeyBase + 4 * index;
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
static unsigned registry_operation(unsigned owner, Message *m) {
    u64 handle = m->value;
    unsigned n = m->n;
    m->n = 0;
    KeyHandle base = {0, KeyAll};
    if (handle != USER_HIVE && handle != (u32)USER_HIVE) {
        if (handle < KeyBase || handle % 4 || (handle - KeyBase) / 4 >= registry->count[owner])
            return 6;
        KeyHandle *h = &registry->opened[owner][(handle - KeyBase) / 4];
        if (!h->key)
            return 6;
        if (m->op == CloseKey) {
            close_key(h);
            return 0;
        }
        base = *h;
        if (registry->keys[h->key].deleted) {
            if (m->op == DeleteOpenKey && !n && (base.access & 0x10000))
                return 0;
            return 1018;
        }
    } else if (m->op == CloseKey)
        return 0; // predefined root is not destroyed
    if (m->op == FlushKey)
        return base.access & KeyQuery ? 0 : 5;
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
    if (!(base.access & KeySet))
        return 5;
    if (m->op == DeleteValue) {
        if (!v)
            return 2;
        v->key = 0;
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
        if (!v->key)
            v->name = name;
        v->key = base.key;
        v->type = m->a;
        v->size = n - m->b;
        memcpy(v->data, m->data + m->b, v->size);
    } else
        return 50;
    state_dirty = 1;
    return 0;
}
