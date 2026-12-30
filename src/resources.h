// The tree belongs to a fully validated, immutable PE mapping. Never
// dereference an alleged HRSRC or HGLOBAL supplied by guest code. Check
// membership in the module before converting it to a data RVA.
enum {
    NoResourceData = 1812,
    NoResourceType = 1813,
    NoResourceName = 1814,
    NoResourceLanguage = 1815
};
typedef struct {
    unsigned number, units;
    u16 name[ImageUnits];
} ResourceKey;
static int resource_key(u64 address, int wide, ResourceKey *key) {
    key->units = 0;
    if (address <= 65535) {
        key->number = address;
        return 1;
    }
    if (!module_name(address, wide, key->name, &key->units))
        return 0;
    if (key->name[0] != '#')
        return key->units <= ResourceNameUnits;
    if (key->units == 1)
        return 0;
    u32 n = 0;
    for (unsigned i = 1; i < key->units; i++) {
        unsigned digit = key->name[i] - '0';
        if (digit > 9 || (n = n * 10 + digit) > 65535)
            return 0;
    }
    key->units = 0;
    key->number = n;
    return 1;
}
static const u8 *resource_root(Module *m) {
    return image_table(m, m->dir[2], m->size[2]);
}
static int key_matches(const u8 *root, u32 label, const ResourceKey *key) {
    if (!(label & ResourceFlag))
        return !key->units && label == key->number;
    const u8 *s = root + (label & ~ResourceFlag);
    if (decode(s, 2) != key->units)
        return 0;
    for (unsigned i = 0; i < key->units; i++)
        if (fold_path(key->name[i]) != fold_path(decode(s + 2 + 2 * i, 2)))
            return 0;
    return 1;
}
static const u8 *resource_child(const u8 *root, const u8 *table, const ResourceKey *key) {
    unsigned count = resource_count(table);
    for (unsigned i = 0; i < count; i++) {
        const u8 *row = table + 16 + 8 * i;
        if (key_matches(root, decode(row, 4), key))
            return root + (decode(row + 4, 4) & ~ResourceFlag);
    }
    return 0;
}
static const u8 *named_resources(Module *m, const ResourceKey *type, const ResourceKey *name) {
    const u8 *root = resource_root(m), *types = resource_child(root, root, type);
    if (!types) {
        last_error = NoResourceType;
        return 0;
    }
    if (!name)
        return types;
    const u8 *languages = resource_child(root, types, name);
    if (!languages)
        last_error = NoResourceName;
    return languages;
}
static const u8 *resource_info(Module *m, const ResourceKey *type, const ResourceKey *name,
                               u16 lang) {
    const u8 *languages = named_resources(m, type, name);
    if (!languages)
        return 0;
    const u8 *root = resource_root(m);
    const u16 preferences[] = {lang, lang & 0x3ff, 0, 0x411, 0x11, 0x409};
    for (unsigned i = 0; i < (lang ? 3u : 6u); i++) {
        ResourceKey key = {.number = preferences[i]};
        const u8 *entry = resource_child(root, languages, &key);
        if (entry)
            return entry;
    }
    if (!lang)
        return root + decode(languages + 20, 4);
    last_error = NoResourceLanguage;
    return 0;
}
static const u8 *resource_member(const u8 *root, const u8 *table, unsigned level, u64 offset,
                                 int payload) {
    unsigned count = resource_count(table);
    for (unsigned i = 0; i < count; i++) {
        u32 next = decode(table + 20 + i * 8, 4) & ~ResourceFlag;
        if (level == 2) {
            if ((payload ? decode(root + next, 4) : next) == offset)
                return root + next;
        } else {
            const u8 *entry = resource_member(root, root + next, level + 1, offset, payload);
            if (entry)
                return entry;
        }
    }
    return 0;
}
static u64 load_string(Module *m, u32 id, u64 dest, int capacity, int wide) {
    if (capacity < 0 || !dest || (!wide && !capacity))
        return error(87);
    ResourceKey type = {.number = StringType}, name = {.number = ((id & 65535) >> 4) + 1};
    const u8 *entry = resource_info(m, &type, &name, 0);
    if (!entry) {
        if (capacity)
            save(dest, wide ? 2 : 1, 0);
        return 0;
    }
    u32 start = decode(entry, 4);
    const u8 *base = image_table(m, start, decode(entry + 4, 4)), *text = base;
    for (unsigned i = 0; i < (id & 15); i++)
        text += 2 + decode(text, 2) * 2;
    unsigned units = decode(text, 2);
    text += 2;
    if (!capacity) {
        save(dest, 8, m->va + start + (text - base));
        return units;
    }
    unsigned limit = capacity - 1;
    if (wide) {
        unsigned copy = units < limit ? units : limit;
        u8 *out = access_at(dest, 2 * copy + 2, W);
        memcpy(out, text, 2 * copy);
        encode(out + 2 * copy, 2, 0);
        return copy;
    }
    unsigned used = 0;
    for (unsigned i = 0; i < units && used < limit; i++) {
        u8 bytes[2];
        unsigned n = encode_sjis(decode(text + 2 * i, 2), bytes);
        if (!n)
            return error(1113);
        if (n > limit - used)
            break;
        memcpy(access_at(dest + used, n, W), bytes, n);
        used += n;
    }
    save(dest + used, 1, 0);
    return used;
}
// An enumeration name is NUL-terminated only for the duration of its
// callback. Put a separate copy on the guest stack below the caller.
static u64 callback_label(const u8 *root, u32 key, int wide) {
    if (!(key & ResourceFlag))
        return key;
    const u8 *s = root + (key & ~ResourceFlag);
    unsigned n = decode(s, 2);
    u64 *sp = &reg[arm ? 31 : 4];
    u64 base = STACK_AT(running);
    if (*sp < base + 512 || *sp > base + stack_bytes(running))
        fail("resource enumeration stack", *sp);
    *sp -= 256;
    u8 *out = access_at(*sp, 256, W);
    if (wide) {
        memcpy(out, s + 2, 2 * n);
        encode(out + 2 * n, 2, 0);
    } else {
        for (unsigned i = 0; i < n; i++) {
            unsigned bytes = encode_sjis(decode(s + 2 + 2 * i, 2), out);
            if (!bytes)
                return error(1113);
            out += bytes;
        }
        *out = 0;
    }
    return *sp;
}
static u64 enumerate_resources(Module *m, const u64 *a, unsigned level, int wide) {
    const u8 *root = resource_root(m), *table = root;
    if (level) {
        ResourceKey type, name;
        if (!resource_key(a[1], wide, &type) || (level == 2 && !resource_key(a[2], wide, &name)))
            return error(87);
        table = named_resources(m, &type, level == 2 ? &name : 0);
        if (!table)
            return 0;
    }
    unsigned count = resource_count(table);
    u64 base = m->va, proc = a[1 + level], payload = a[2 + level];
    if (!proc)
        return error(87);
    access_at(proc, arm ? 4 : 1, X);
    for (unsigned i = 0; i < count; i++) {
        u32 label = decode(table + 16 + 8 * i, 4);
        u64 original_sp = reg[arm ? 31 : 4];
        u64 key = callback_label(root, label, wide);
        if (!key && (label & ResourceFlag)) {
            reg[arm ? 31 : 4] = original_sp;
            return 0;
        }
        u32 more;
        if (!level)
            more = call_guest4(proc, base, key, payload, 0);
        else if (level == 1)
            more = call_guest4(proc, base, a[1], key, payload);
        else
            more = call_guest5(proc, base, a[1], a[2], key, payload);
        reg[arm ? 31 : 4] = original_sp;
        if (!more)
            return error(15106);
        if (m->va != base)
            return error(6);
    }
    return 1;
}
#include "menuassets.h"
#include "owned.h"
#include "dlgassets.h"
#include "msgbox.h"
#include "comdlg.h"
static u64 resource_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiCommDlgExtendedError:
        return threads[running].dialog_error;
    case ApiGetFileTitleA:
    case ApiGetFileTitleW:
        return file_title(id == ApiGetFileTitleW, a);
    case ApiGetOpenFileNameA:
    case ApiGetOpenFileNameW:
    case ApiGetSaveFileNameA:
    case ApiGetSaveFileNameW:
        return picker_dialog(id, a[0]);
    case ApiMessageBoxA:
    case ApiMessageBoxW:
    case ApiMessageBoxExA:
    case ApiMessageBoxExW:
    case ApiMessageBoxIndirectA:
    case ApiMessageBoxIndirectW:
        return message_box(id, a);
    case ApiCreateDialogParamW:
    case ApiCreateDialogIndirectParamW:
    case ApiDialogBoxParamW:
    case ApiDialogBoxIndirectParamW:
        return load_dialog(id, a);
    case ApiLoadMenuW:
    case ApiLoadMenuA:
        return load_menu_resource(a[0], a[1], id == ApiLoadMenuW);
    case ApiLoadMenuIndirectW:
    case ApiLoadMenuIndirectA:
        return parse_menu((UiStream){.base = a[0], .length = IndirectMenuBytes});
    case ApiLoadAcceleratorsW:
    case ApiLoadAcceleratorsA:
    case ApiCopyAcceleratorTableW:
    case ApiCopyAcceleratorTableA:
    case ApiCreateAcceleratorTableW:
    case ApiCreateAcceleratorTableA:
    case ApiDestroyAcceleratorTable:
    case ApiTranslateAcceleratorW:
    case ApiTranslateAcceleratorA:
        return accelerator_api(id, a);
    }
    int lock = id == ApiLockResource;
    int index = lock || a[0] ? by_module_address(a[0], !lock) : 0;
    if (index < 0)
        return error(6);
    Module *m = module_image(index);
    if (!m->size[2])
        return error(NoResourceData);
    const u8 *root = resource_root(m);
    if (lock || id == ApiSizeofResource || id == ApiLoadResource) {
        u64 offset = lock ? a[0] - m->va : a[1] - m->va - m->dir[2];
        const u8 *entry = resource_member(root, root, 0, offset, lock);
        if (!entry)
            return error(6);
        if (id == ApiSizeofResource)
            return decode(entry + 4, 4);
        return m->va + decode(entry, 4);
    }
    if (id == ApiLoadStringA || id == ApiLoadStringW)
        return load_string(m, a[1], a[2], (int)a[3], id == ApiLoadStringW);
    if (id == ApiEnumResourceTypesW || id == ApiEnumResourceTypesA)
        return enumerate_resources(m, a, 0, id == ApiEnumResourceTypesW);
    if (id == ApiEnumResourceNamesW || id == ApiEnumResourceNamesA)
        return enumerate_resources(m, a, 1, id == ApiEnumResourceNamesW);
    if (id == ApiEnumResourceLanguagesW || id == ApiEnumResourceLanguagesA)
        return enumerate_resources(m, a, 2, id == ApiEnumResourceLanguagesW);
    int extended = id == ApiFindResourceExW || id == ApiFindResourceExA;
    int wide = id == ApiFindResourceW || id == ApiFindResourceExW;
    ResourceKey type, name;
    if (!resource_key(a[extended ? 1 : 2], wide, &type) ||
        !resource_key(a[extended ? 2 : 1], wide, &name))
        return error(87);
    const u8 *info = resource_info(m, &type, &name, extended ? a[3] : 0);
    return info ? m->va + m->dir[2] + (info - root) : 0;
}
