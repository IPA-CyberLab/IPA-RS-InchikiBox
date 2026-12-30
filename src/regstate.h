// Registry data follows the file records. Handles and deleted keys are
// process-lifetime objects and never enter the persistent image.
enum { KeyExtras = 0x8000, MachineKey = 0x4000, KeyExtraBytes = 14 };
static unsigned reg_save(u8 *p, unsigned used) {
    unsigned keys = 0, values = 0;
    if (!registry)
        return used;
    for (unsigned i = 1; i <= KeyLimit; i++) {
        RegistryKey *k = &registry->keys[i];
        if (!k->path.ch[0] || k->deleted)
            continue;
        unsigned n = units(&k->path);
        if (4 + KeyExtraBytes + n * 2 > state_room() - used)
            fail("state key size", i);
        encode(p + used, 2, i);
        encode(p + used + 2, 2, n | KeyExtras | (k->machine ? MachineKey : 0));
        encode(p + used + 4, 8, k->written);
        encode(p + used + 12, 2, k->max_child);
        encode(p + used + 14, 2, k->max_name);
        encode(p + used + 16, 2, k->max_data);
        used += 4 + KeyExtraBytes;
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
        if (8 + n * 2 + v->size > state_room() - used)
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
        unsigned index = decode(p + pos, 2), field = decode(p + pos + 2, 2);
        unsigned n = (field & ~(KeyExtras | MachineKey)) * 2;
        pos += 4;
        // Old snapshots have no time. Keep zero until the next write.
        RegistryKey record = {.machine = !!(field & MachineKey)};
        if (field & KeyExtras) {
            if (used - pos < KeyExtraBytes)
                fail("short state key metadata", i);
            record.written = decode(p + pos, 8);
            record.max_child = decode(p + pos + 8, 2);
            record.max_name = decode(p + pos + 10, 2);
            record.max_data = decode(p + pos + 12, 2);
            if (record.max_child >= NameUnits || record.max_name >= NameUnits ||
                record.max_data > ValueBytes)
                fail("invalid state key maxima", i);
            pos += KeyExtraBytes;
        }
        if (!index || index > KeyLimit || registry->keys[index].path.ch[0] || n > used - pos ||
            !registry_name(&record.path, p + pos, n, 1) ||
            registry_key_at(registry->keys, &record.path, record.machine) ||
            (record.machine && (!(field & KeyExtras) || (!machine_software(&record.path) &&
                                                     !env_machine_node(&record.path)))))
            fail("invalid state key", i);
        registry->keys[index] = record;
        pos += n;
    }
    // A path cannot outlive any of its parents. IDs need not be consecutive.
    for (unsigned i = 1; i <= KeyLimit; i++) {
        unsigned machine = registry->keys[i].machine;
        Name name = registry->keys[i].path;
        for (unsigned j = 0; name.ch[j]; j++) {
            if (name.ch[j] == '\\') {
                name.ch[j] = 0;
                if (!registry_key_at(registry->keys, &name, machine))
                    fail("orphan state key", i);
                name.ch[j] = '\\';
            }
        }
        if (name.ch[0] && !machine)
            add_child_key(&name);
        else if (machine && key_leaf(&name)) {
            unsigned leaf = key_leaf(&name);
            name.ch[leaf - 1] = 0;
            RegistryKey *parent = registry->keys + registry_key_at(registry->keys, &name, 1);
            parent->children++;
            unsigned len = units(&registry->keys[i].path) - leaf;
            if (len > parent->max_child)
                parent->max_child = len;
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
            (registry->keys[key].machine &&
             (name_equal_folded(&registry->keys[key].path, machine_keys + 1) ||
              (env_machine_node(&registry->keys[key].path) &&
               (!same_name(&registry->keys[key].path, &env_machine_key) ||
                !same_name(&name, &env_path_name))))) ||
            find_value(key, &name))
            fail("invalid state value", i);
        RegistryValue *v = &registry->values[i];
        v->key = key;
        v->name = name;
        v->type = type;
        v->size = size;
        count_key_value(v, 1);
        memcpy(v->data, p + pos + n, size);
        pos += n + size;
    }
    for (unsigned i = 1; i <= KeyLimit; i++) {
        const RegistryKey *k = &registry->keys[i];
        if ((!k->children && k->max_child) || (!k->values && (k->max_data || k->max_name)))
            fail("state key maxima without entries", i);
    }
    return pos;
}
