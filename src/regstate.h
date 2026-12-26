// Registry data follows the file records. Handles and deleted keys are
// process-lifetime objects and never enter the persistent image.
static unsigned reg_save(u8 *p, unsigned used) {
    unsigned keys = 0, values = 0;
    if (!registry)
        return used;
    for (unsigned i = 1; i <= KeyLimit; i++) {
        RegistryKey *k = &registry->keys[i];
        if (!k->path.ch[0] || k->deleted)
            continue;
        unsigned n = units(&k->path);
        if (4 + n * 2 > SlotBytes - used)
            fail("state key size", i);
        encode(p + used, 2, i);
        encode(p + used + 2, 2, n);
        used += 4;
        for (unsigned j = 0; j < n; j++)
            encode(p + used + 2 * j, 2, k->path.ch[j]);
        used += 2 * n;
        keys++;
    }
    for (unsigned i = 0; i < ValueLimit; i++) {
        RegistryValue *v = &registry->values[i];
        if (!v->key)
            continue;
        unsigned n = units(&v->name);
        if (8 + n * 2 + v->size > SlotBytes - used)
            fail("state value size", i);
        encode(p + used, 2, v->key);
        encode(p + used + 2, 2, n);
        encode(p + used + 4, 2, v->type);
        encode(p + used + 6, 2, v->size);
        used += 8;
        for (unsigned j = 0; j < n; j++)
            encode(p + used + 2 * j, 2, v->name.ch[j]);
        used += 2 * n;
        memcpy(p + used, v->data, v->size);
        used += v->size;
        values++;
    }
    encode(p + 28, 2, keys);
    encode(p + 30, 2, values);
    return used;
}
static unsigned reg_load(const u8 *p, unsigned pos, unsigned used) {
    unsigned keys = decode(p + 28, 2), values = decode(p + 30, 2);
    if (keys > KeyLimit || values > ValueLimit)
        fail("state registry count", keys);
    for (unsigned i = 0; i < keys; i++) {
        if (used - pos < 4)
            fail("short state key", i);
        unsigned index = decode(p + pos, 2), n = decode(p + pos + 2, 2) * 2;
        pos += 4;
        Name name = {0};
        if (!index || index > KeyLimit || registry->keys[index].path.ch[0] || n > used - pos ||
            !registry_name(&name, p + pos, n, 1) || find_key(&name))
            fail("invalid state key", i);
        registry->keys[index].path = name;
        pos += n;
    }
    // A path cannot outlive any of its parents. IDs need not be consecutive.
    for (unsigned i = 1; i <= KeyLimit; i++) {
        Name name = registry->keys[i].path;
        for (unsigned j = 0; name.ch[j]; j++) {
            if (name.ch[j] == '\\') {
                name.ch[j] = 0;
                if (!find_key(&name))
                    fail("orphan state key", i);
                name.ch[j] = '\\';
            }
        }
    }
    for (unsigned i = 0; i < values; i++) {
        if (used - pos < 8)
            fail("short state value", i);
        unsigned key = decode(p + pos, 2), n = decode(p + pos + 2, 2) * 2;
        unsigned type = decode(p + pos + 4, 2), size = decode(p + pos + 6, 2);
        pos += 8;
        Name name = {0};
        if (!key || key > KeyLimit || !registry->keys[key].path.ch[0] || n + size > used - pos ||
            !registry_name(&name, p + pos, n, 0) || !valid_type(type, size) ||
            find_value(key, &name))
            fail("invalid state value", i);
        RegistryValue *v = &registry->values[i];
        v->key = key;
        v->name = name;
        v->type = type;
        v->size = size;
        memcpy(v->data, p + pos + n, size);
        pos += n + size;
    }
    return pos;
}
