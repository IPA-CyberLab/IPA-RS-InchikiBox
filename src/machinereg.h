// Read-only machine view. The built-in version branch cannot be
// shadowed. Package software keys use this volume's own registry budget
// and are visible only to the 64-bit view.
#include "target.h"
// The only persistent addition to the synthetic environment is one
// relative directory created by an assigned product. A guest cannot pass
// an arbitrary environment block, registry path or command to the broker.
#include "guestnames.h"
static const Name env_machine_root = {u"SYSTEM"};
static const Name env_machine_key = {u"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"};
static const Name env_path_name = {u"Path"};
static const u16 env_path_start[] = GUEST_PROFILE u";" GUEST_PROFILE u"\\";
static Name session_path_folder;
static int env_machine_node(const Name *path) {
    unsigned n = units(path);
    if (!n || n > units(&env_machine_key) || (env_machine_key.ch[n] && env_machine_key.ch[n] != '\\'))
        return 0;
    for (unsigned i = 0; i < n; ++i)
        if (env_machine_key.ch[i] != path->ch[i])
            return 0;
    return 1;
}
#define CLASSES_HIVE 0xffffffff80000000ul
#define MACHINE_HIVE 0xffffffff80000002ul
static const Name machine_keys[] = {{u""},
                                    {u"SOFTWARE"},
                                    {u"SOFTWARE\\Microsoft"},
                                    {u"SOFTWARE\\Microsoft\\Windows NT"},
                                    {u"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"}};
static const struct {
    Name name;
    u32 type, number;
} version_entries[] = {{{u"CurrentMajorVersionNumber"}, 4, TargetMajor},
                       {{u"CurrentMinorVersionNumber"}, 4, TargetMinor},
                       {{u"CurrentBuildNumber"}, 1, TargetBuild},
                       {{u"CurrentBuild"}, 1, TargetBuild},
                       {{u"UBR"}, 4, TargetRevision}};
enum {
    MachineBase = KeyLimit + 1,
    MachineVersion = sizeof(machine_keys) / sizeof(*machine_keys) - 1,
    VersionEntries = sizeof(version_entries) / sizeof(*version_entries)
};
static u64 machine_epoch;
static const Name class_root = {u"Software\\Classes"};
static int machine_software(const Name *path) {
    return name_equal_folded(path, machine_keys + 1) ||
           (subkey(path, machine_keys + 1) && !name_equal_folded(path, machine_keys + 2) &&
            !subkey(path, machine_keys + 2));
}
static unsigned machine_saved(const Name *path) {
    return registry_key_at(registry->keys, path, 1);
}
static unsigned machine_software_root(unsigned view) {
    return view & KeyView32 ? 0 : machine_saved(machine_keys + 1);
}
static int machine_extended(unsigned node) {
    unsigned i = node - MachineVersion;
    return node > MachineVersion && i <= KeyLimit && registry->keys[i].machine &&
           registry->keys[i].path.ch[0] && !registry->keys[i].deleted;
}
static void machine_entry(RegistryValue *v, unsigned index) {
    v->name = version_entries[index].name;
    v->type = version_entries[index].type;
    unsigned number = version_entries[index].number;
    if (v->type == 4) {
        v->size = 4;
        encode(v->data, 4, number);
    } else {
        u16 digits[10];
        unsigned count = 0;
        do {
            digits[count++] = '0' + number % 10;
            number /= 10;
        } while (number);
        for (unsigned j = 0; j < count; j++)
            encode(v->data + 2 * j, 2, digits[count - j - 1]);
        encode(v->data + 2 * count, 2, 0);
        v->size = 2 * count + 2;
    }
}
#include "installedapps.h"
static u32 machine_issue_key(unsigned owner, unsigned node, unsigned access, unsigned view,
                              Message *m) {
    if (access & ~(KeyQuery | KeyEnumerate | KeyNotify | 0x20000u))
        return 5;
    unsigned index = key_slot(owner);
    if (index == OpenCount)
        return 4;
    registry->opened[owner][index] = (KeyHandle){MachineBase + node, access | view, 0};
    m->c = 2;
    m->a = issue_number(index, KeyBase, KeyTags, &registry->count[owner], registry->tags[owner]);
    return 0;
}
static u32 machine_open(unsigned owner, unsigned base, KeyHandle parent, const Name *name,
                        Message *m) {
    unsigned view = m->a & (KeyView64 | KeyView32);
    unsigned access = m->a & ~(KeyView64 | KeyView32);
    if (view == (KeyView32 | KeyView64))
        return 87;
    if (access & ~KeyAll)
        return 50;
    if (!view)
        view = parent.access & (KeyView32 | KeyView64);
    if (base > MachineVersion && (view & KeyView32))
        return 50;
    Name path = base > MachineVersion ? registry->keys[base - MachineVersion].path :
                                        machine_keys[base];
    unsigned pos = units(&path), n = units(name);
    if (pos)
        path.ch[pos++] = '\\';
    if (pos + n >= NameUnits)
        return 206;
    memcpy(path.ch + pos, name->ch, n * 2);
    unsigned node = base + 1;
    while (node <= MachineVersion && !name_equal_folded(&path, machine_keys + node))
        node++;
    if (node > MachineVersion) {
        unsigned saved = machine_saved(&path);
        if (!saved || (view & KeyView32))
            return 2;
        node = MachineVersion + saved;
    }
    return machine_issue_key(owner, node, access, view, m);
}
// Merge the built-in Microsoft branch with immediate product children
// of SOFTWARE. Both the summary and the index honor the parent's view.
static unsigned machine_child(unsigned node, unsigned view, unsigned index) {
    if (node >= ArpWindows || (node == 2 && arp_visible(view)))
        return arp_child(node, view, index);
    if (node > MachineVersion) {
        unsigned child = child_index(node - MachineVersion, index);
        return child ? MachineVersion + child : 0;
    }
    if (node == MachineVersion)
        return 0;
    if (!node && index == 1 && !(view & KeyView32)) {
        unsigned key = machine_saved(&env_machine_root);
        return key ? MachineVersion + key : 0;
    }
    unsigned root = node == 1 ? machine_software_root(view) : 0;
    if (!root)
        return index ? 0 : node + 1;
    unsigned prefix = units(machine_keys + 1) + 1;
    unsigned built = 1;
    for (unsigned pos = 0; pos <= KeyLimit; pos++) {
        unsigned child = child_index(root, pos);
        if (built && (!child || earlier_key(machine_keys + 2, &registry->keys[child].path, prefix))) {
            if (!index)
                return 2;
            index--;
            built = 0;
        }
        if (!child)
            break;
        if (!index--)
            return MachineVersion + child;
    }
    return 0;
}
static void machine_summary(unsigned node, unsigned view, Message *m) {
    if (node >= ArpWindows) {
        arp_summary(node, m);
        return;
    }
    if (node > MachineVersion) {
        registry_key_summary(&registry->keys[node - MachineVersion], m);
        return;
    }
    RegistryKey key = {.path = machine_keys[node], .written = machine_epoch};
    if (node < MachineVersion) {
        key.children = 1;
        if (node == 2 && arp_visible(view))
            key.children++;
        if (!node && !(view & KeyView32) && machine_saved(&env_machine_root))
            key.children++;
        const Name *child = machine_keys + node + 1;
        key.max_child = units(child) - key_leaf(child);
        unsigned root = node == 1 ? machine_software_root(view) : 0;
        if (root) {
            const RegistryKey *other = registry->keys + root;
            key.children += other->children;
            if (key.max_child < other->max_child)
                key.max_child = other->max_child;
            if (key.written < other->written)
                key.written = other->written;
        }
    } else {
        key.values = VersionEntries;
        for (unsigned i = 0; i < VersionEntries; i++) {
            RegistryValue value;
            machine_entry(&value, i);
            unsigned chars = units(&value.name);
            if (chars > key.max_name)
                key.max_name = chars;
            if (value.size > key.max_data)
                key.max_data = value.size;
        }
    }
    registry_key_summary(&key, m);
}
static u32 machine_operation(unsigned owner, KeyHandle base, Message *m, unsigned n) {
    unsigned node = base.key - MachineBase;
    if (node >= ArpWindows ? node > ArpProduct || !arp_visible(base.access)
                           : node > MachineVersion && !machine_extended(node))
        return 6;
    if (m->op == CloseKey)
        return 0; // predefined handle
    if (m->op == WatchKey || m->op == FlushKey)
        return 50;
    if (m->op == CreateKey || m->op == CreateRelativeKey || m->op == DeleteKey ||
        m->op == DeleteOpenKey || m->op == SetValue || m->op == DeleteValue)
        return 5;
    if (m->op == ReadKeyInfo || m->op == IndexKey) {
        if (n || m->b)
            return 87;
        if (m->op == IndexKey) {
            if (!(base.access & KeyEnumerate))
                return 5;
            node = machine_child(node, base.access, m->a);
            if (!node)
                return 259;
        } else if (!(base.access & KeyQuery))
            return 5;
        machine_summary(node, base.access, m);
        return 0;
    }
    Name name = {0};
    int path = (m->op == OpenKey || m->op == OpenRelativeKey);
    if (path && m->b == n && (node <= 2 || node >= ArpWindows)) {
        unsigned view = m->a & (KeyView64 | KeyView32);
        if (view == (KeyView64 | KeyView32))
            return 87;
        if (!view)
            view = base.access & (KeyView64 | KeyView32);
        unsigned panel = arp_lookup(node, view, m->data, n);
        if (panel) {
            unsigned access = m->a & ~(KeyView64 | KeyView32);
            return (access & ~KeyAll) ? 50 : machine_issue_key(owner, panel, access, view, m);
        }
        if (node >= ArpWindows || (n >= 2 * NameUnits && n <= 4 * NameUnits && !(n & 1)))
            return 2;
    }
    if (n > FileBytes || m->b != n || !registry_name(&name, m->data, n, path))
        return 87;
    if (path)
        return machine_open(owner, node, base, &name, m);
    if (!(base.access & KeyQuery))
        return 5;
    if (node >= ArpWindows)
        return arp_query(node, &name, m, n);
    if (node > MachineVersion) {
        unsigned key = node - MachineVersion;
        if (m->op == QueryValue) {
            RegistryValue *v = find_value(key, &name);
            return v ? registry_query(v, m) : 2;
        }
        if (m->op == IndexValue)
            return n ? 87 : registry_info(key, &name, m);
        return m->op == ReadValueInfo ? registry_info(key, &name, m) : 50;
    }
    unsigned index = 0, count = node == MachineVersion ? VersionEntries : 0;
    if (m->op == IndexValue) {
        if (n)
            return 87;
        if (m->a >= count)
            return 259;
        index = m->a;
    } else if (m->op == ReadValueInfo || m->op == QueryValue) {
        while (index < count && !name_equal_folded(&name, &version_entries[index].name))
            index++;
        if (index >= count)
            return 2;
    } else
        return 50;
    RegistryValue value;
    machine_entry(&value, index);
    if (m->op == QueryValue)
        return registry_query(&value, m);
    return registry_value_info(&value, m);
}
// Per-machine classes can be read through HKCR when there is no user
// overlay. Merged user/machine views require separate name resolution.
static u32 machine_classes(unsigned owner, Message *m, unsigned n) {
    if (m->op == CloseKey)
        return 0;
    if (find_key(&class_root))
        return 50;
    unsigned root = machine_saved(&class_root);
    if (!root)
        return 2;
    KeyHandle h = {MachineBase + MachineVersion + root, KeyAll, 0};
    return machine_operation(owner, h, m, n);
}
