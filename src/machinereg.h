// The machine view is a small, immutable tree supplied by the target
// profile. It never consults HKCU, the broker environment, or host files.
// Both registry views have the same built-in version values. There is
// no implied sharing of any subsequently implemented mutable software key.
#include "target.h"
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
static u32 machine_open(unsigned owner, unsigned base, KeyHandle parent, const Name *name,
                        Message *m) {
    unsigned view = m->a & (KeyView64 | KeyView32);
    unsigned access = m->a & ~(KeyView64 | KeyView32);
    if (view == (KeyView32 | KeyView64))
        return 87;
    if (access & ~KeyAll)
        return 50;
    Name path = machine_keys[base];
    unsigned pos = units(&path), n = units(name);
    if (pos)
        path.ch[pos++] = '\\';
    if (pos + n >= NameUnits)
        return 206;
    memcpy(path.ch + pos, name->ch, n * 2);
    unsigned node = base + 1;
    while (node <= MachineVersion && !name_equal_folded(&path, machine_keys + node))
        node++;
    if (node > MachineVersion)
        return 2;
    if (access & ~(KeyQuery | KeyEnumerate | KeyNotify | 0x20000u))
        return 5;
    unsigned index = key_slot(owner);
    if (index == OpenCount)
        return 4;
    if (!view)
        view = parent.access & (KeyView32 | KeyView64);
    registry->opened[owner][index] = (KeyHandle){MachineBase + node, access | view, 0};
    m->c = 2;
    m->a = issue_number(index, KeyBase, KeyTags, &registry->count[owner], registry->tags[owner]);
    return 0;
}
static void machine_summary(unsigned node, Message *m) {
    RegistryKey key = {.path = machine_keys[node], .written = machine_epoch};
    if (node < MachineVersion) {
        key.children = 1;
        const Name *child = machine_keys + node + 1;
        key.max_child = units(child) - key_leaf(child);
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
    if (node > MachineVersion)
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
            if (m->a || node == MachineVersion)
                return 259;
            node++;
        } else if (!(base.access & KeyQuery))
            return 5;
        machine_summary(node, m);
        return 0;
    }
    Name name = {0};
    int path = (m->op == OpenKey || m->op == OpenRelativeKey);
    if (n > FileBytes || m->b != n || !registry_name(&name, m->data, n, path))
        return 87;
    if (path)
        return machine_open(owner, node, base, &name, m);
    if (!(base.access & KeyQuery))
        return 5;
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
