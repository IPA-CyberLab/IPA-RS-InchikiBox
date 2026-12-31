// This draft is private to a synchronous broker call. Rebuild from the
// current hive at commit, so a new value or a pending deletion between
// prepare and commit still makes the whole file transaction fail.
typedef struct {
    RegistryKey keys[KeyLimit + 1];
    RegistryValue values[ValueLimit];
    u32 names, data;
    const u8 *records;
    unsigned bytes;
} RegDraft;
_Static_assert(KeyLimit < 32, "registry notification masks");
static u32 deploy_reg_edit(RegDraft *draft, const RegEdit *edit) {
    Name path;
    RegEdit env;
    if (edit->root == RegPathAppend) {
        if (!product_reg_valid(edit))
            return 13;
        MemoryFile *folder = find_disk(&edit->key);
        if (!folder || !folder->directory || folder->pending)
            return 3;
        path = env_machine_key;
        env = (RegEdit){.root = 2, .type = 2, .key = path, .value = env_path_name};
        env.size = encode_machine_path(env.data, &edit->key);
        edit = &env;
    } else if (!product_reg_path(&path, edit->root, &edit->key))
        return 5;
    unsigned machine = (edit->root & ~RegKeyOnly) != 1;
    unsigned parent = 0;
    for (unsigned i = 0;; i++) {
        unsigned next = path.ch[i];
        if (next && next != '\\')
            continue;
        path.ch[i] = 0;
        unsigned id = registry_key_at(draft->keys, &path, machine);
        if (!id) {
            for (id = 1; id <= KeyLimit && draft->keys[id].path.ch[0]; id++)
                ;
            if (id > KeyLimit)
                return 8;
            draft->keys[id] = (RegistryKey){.path = path, .machine = machine, .written = disk_now};
            if (parent || !machine) {
                RegistryKey *key = draft->keys + parent;
                key->written = disk_now;
                key->children++;
                unsigned n = i - key_leaf(&path);
                if (n > key->max_child)
                    key->max_child = n;
                if (!machine)
                    draft->names |= 1u << parent;
            }
        }
        if (draft->keys[id].deleted)
            return 1018;
        parent = id;
        if (!next)
            break;
        path.ch[i] = next;
    }
    if (edit->root & RegKeyOnly)
        return 0;
    RegistryValue *free = 0;
    for (unsigned i = 0; i < ValueLimit; i++) {
        RegistryValue *v = draft->values + i;
        if (v->key == parent && name_equal_folded(&v->name, &edit->value))
            return 183; // no replacement, even for a duplicate inside this batch
        if (!free && !v->key)
            free = v;
    }
    if (!free || !value_room(&registry->node, draft->values, free, &edit->value, edit->size))
        return 8;
    *free = (RegistryValue){.key = parent, .name = edit->value,
                            .type = edit->type, .size = edit->size};
    memcpy(free->data, edit->data, edit->size);
    RegistryKey *key = draft->keys + parent;
    key->written = disk_now;
    key->values++;
    unsigned len = units(&edit->value);
    if (len > key->max_name)
        key->max_name = len;
    if (edit->size > key->max_data)
        key->max_data = edit->size;
    if (!machine)
        draft->data |= 1u << parent;
    return 0;
}
static u32 deploy_reg_prepare(RegDraft *draft, const ProductRecord *product, const u8 *p,
                              unsigned *remaining) {
    if (*remaining < 8 || decode(p, 8) != decode(reg_marker, 8))
        return 0;
    if (*remaining <= RegBatchHeader)
        return 13;
    unsigned size = decode(p + 8, 2);
    if (!size || size > RegBatchLimit || size > *remaining - RegBatchHeader)
        return 13;
    if (!registry || !assigned_package[0])
        return 5;
    for (unsigned i = 0; i < 38; i++)
        if (assigned_package[i] != product->fields[ProductPackage].ch[i])
            return 1625;
    memcpy(draft->keys, registry->keys, sizeof draft->keys);
    memcpy(draft->values, registry->values, sizeof draft->values);
    draft->names = draft->data = 0;
    for (unsigned pos = 0; pos < size;) {
        RegEdit edit;
        if (!product_reg_read(&edit, p + RegBatchHeader, size, &pos))
            return 13;
        u32 status = deploy_reg_edit(draft, &edit);
        if (status)
            return status;
    }
    draft->records = p + RegBatchHeader;
    draft->bytes = size;
    *remaining -= RegBatchHeader + size;
    return 0;
}
static int deploy_reg_targets(const RegDraft *draft, const ProductLinks *links) {
    for (unsigned i = 0; i < links->n;) {
        ProductLink link;
        if (!product_link_read(links, &i, &link))
            return 0;
        if (link.kind != LinkRegistry)
            continue;
        int found = 0;
        for (unsigned pos = 0; pos < draft->bytes;) {
            RegEdit edit;
            if (!product_reg_read(&edit, draft->records, draft->bytes, &pos))
                return 0;
            if (edit.root == link.root && name_equal_folded(&edit.key, &link.name) &&
                name_equal_folded(&edit.value, &link.value)) {
                found = 1;
                break;
            }
        }
        if (!found)
            return 0;
    }
    return 1;
}
static void deploy_reg_commit(const RegDraft *draft) {
    if (!draft->bytes)
        return;
    memcpy(registry->keys, draft->keys, sizeof draft->keys);
    memcpy(registry->values, draft->values, sizeof draft->values);
    for (unsigned i = 0; i <= KeyLimit; i++) {
        u32 reasons = (draft->names >> i & 1 ? KeyNamesChanged : 0) |
                      (draft->data >> i & 1 ? KeyValuesChanged : 0);
        if (reasons)
            key_changed(registry->keys + i, reasons);
    }
}
