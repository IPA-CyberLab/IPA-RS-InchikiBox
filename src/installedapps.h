// HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall is a
// projection of the committed product. No worker supplies keys or values.
#include "productfields.h"
#include "dateparts.h"
enum {
    ArpWindows = MachineVersion + KeyLimit + 1,
    ArpVersion, ArpUninstall, ArpProduct
};
static const Name arp_branches[] = {{u"Windows"}, {u"CurrentVersion"}, {u"Uninstall"}};
static int arp_visible(unsigned view) {
    return saved_product.panel && !(view & KeyView32);
}
static const Name *arp_leaf(unsigned node) {
    return node == ArpProduct ? saved_product.fields + ProductId : arp_branches + (node - ArpWindows);
}
static unsigned arp_child(unsigned node, unsigned view, unsigned index) {
    if (!arp_visible(view))
        return 0;
    if (node == 2)
        return !index ? ArpWindows : index == 1 ? 3 : 0;
    return !index && node >= ArpWindows && node < ArpProduct ? node + 1 : 0;
}
// Resolve exact path components, including opens relative to an existing
// handle. A complete product path exceeds the ordinary Name length.
static unsigned arp_lookup(unsigned node, unsigned view, const u8 *text, unsigned bytes) {
    if (!arp_visible(view) || !bytes || bytes > 4 * NameUnits || (bytes & 1) ||
        (node > 2 && node < ArpWindows) || node >= ArpProduct)
        return 0;
    unsigned pos = 0;
    while (pos < bytes) {
        Name leaf = {0};
        unsigned start = pos;
        while (pos < bytes && decode(text + pos, 2) != '\\')
            pos += 2;
        if (pos == start || !registry_name(&leaf, text + start, pos - start, 1))
            return 0;
        if (node < 2) {
            static const Name ancestors[] = {{u"SOFTWARE"}, {u"Microsoft"}};
            if (!name_equal_folded(&leaf, ancestors + node))
                return 0;
            node++;
        } else {
            unsigned child = arp_child(node, view, 0);
            if (!child || !name_equal_folded(&leaf, arp_leaf(child)))
                return 0;
            node = child;
        }
        if (pos != bytes && (pos += 2) == bytes)
            return 0;
    }
    return node >= ArpWindows ? node : 0;
}
enum {
    PanelTitle, PanelVersion, PanelPublisher, PanelLanguage, PanelPacked, PanelMajor, PanelMinor,
    PanelSize, PanelInstaller, PanelDate, PanelIcon, PanelNoModify, PanelNoRepair, PanelNoRemove,
    PanelRemove, PanelChange, PanelCount
};
static const Name panel_values[PanelCount] = {
    {u"DisplayName"}, {u"DisplayVersion"}, {u"Publisher"}, {u"Language"}, {u"Version"},
    {u"VersionMajor"}, {u"VersionMinor"}, {u"EstimatedSize"}, {u"WindowsInstaller"},
    {u"InstallDate"}, {u"DisplayIcon"}, {u"NoModify"}, {u"NoRepair"}, {u"NoRemove"},
    {u"UninstallString"}, {u"ModifyPath"}
};
static int arp_includes(unsigned index) {
    unsigned flags = saved_product.panel;
    switch (index) {
    case PanelIcon: return !!saved_product.icon.ch[0];
    case PanelNoModify: return !!(flags & ArpNoModify);
    case PanelNoRepair: return !!(flags & ArpNoRepair);
    case PanelNoRemove: return !!(flags & ArpNoRemove);
    case PanelRemove: return !(flags & ArpNoRemove);
    case PanelChange: return !(flags & ArpNoModify);
    default: return index < PanelCount;
    }
}
static void arp_entry(RegistryValue *value, unsigned index) {
    const ProductRecord *r = &saved_product;
    const u16 *text = 0, *suffix = 0;
    u16 date[9] = {0};
    u32 number = 1;
    value->name = panel_values[index];
    switch (index) {
    case PanelTitle: text = r->fields[ProductTitle].ch; break;
    case PanelVersion: text = r->fields[ProductVersion].ch; break;
    case PanelPublisher: text = r->fields[ProductPublisher].ch; break;
    case PanelLanguage: product_number(r->fields + ProductLanguage, 0, &number); break;
    case PanelPacked:
    case PanelMajor:
    case PanelMinor:
        product_number(r->fields + ProductVersion, 1, &number);
        if (index != PanelPacked)
            number = (number >> (index == PanelMajor ? 24 : 16)) & 255;
        break;
    case PanelSize: number = r->kilobytes; break;
    case PanelDate: {
        Civil d = civil_time(r->installed + JST_OFFSET);
        unsigned ymd = d.year * 10000 + d.month * 100 + d.day;
        for (unsigned i = 8; i; i--, ymd /= 10)
            date[i - 1] = '0' + ymd % 10;
        text = date;
        break;
    }
    case PanelIcon:
        text = GUEST_PROFILE u"\\";
        suffix = r->icon.ch;
        break;
    case PanelRemove:
    case PanelChange:
        text = (index == PanelRemove && (r->panel & ArpNoModify)) ? u"MsiExec.exe /X" : u"MsiExec.exe /I";
        suffix = r->fields[ProductId].ch;
        break;
    default: break;
    }
    if (!text) {
        value->size = value->type = 4;
        encode(value->data, 4, number);
        return;
    }
    _Static_assert(ValueBytes >= 2 * (NameUnits + 32), "registry product string");
    unsigned n = 0;
    while (*text)
        encode(value->data + 2 * n++, 2, *text++);
    while (suffix && *suffix)
        encode(value->data + 2 * n++, 2, *suffix++);
    encode(value->data + 2 * n, 2, 0);
    value->type = 1;
    value->size = 2 * n + 2;
}
static void arp_summary(unsigned node, Message *m) {
    RegistryKey k = {.path = *arp_leaf(node), .written = saved_product.installed};
    if (node < ArpProduct) {
        k.children = 1;
        k.max_child = units(arp_leaf(node + 1));
    } else {
        for (unsigned i = 0; i < PanelCount; ++i) {
            if (!arp_includes(i))
                continue;
            RegistryValue v;
            arp_entry(&v, i);
            ++k.values;
            if (k.max_name < units(&v.name))
                k.max_name = units(&v.name);
            if (k.max_data < v.size)
                k.max_data = v.size;
        }
    }
    registry_key_summary(&k, m);
}
static u32 arp_query(unsigned node, const Name *name, Message *m, unsigned n) {
    if (m->op == IndexValue && n)
        return 87;
    if (m->op != QueryValue && m->op != IndexValue && m->op != ReadValueInfo)
        return 50;
    unsigned skip = m->a;
    for (unsigned i = 0; node == ArpProduct && i < PanelCount; ++i) {
        if (!arp_includes(i))
            continue;
        if (m->op == IndexValue ? !!skip-- : !name_equal_folded(name, panel_values + i))
            continue;
        RegistryValue value;
        arp_entry(&value, i);
        return m->op == QueryValue ? registry_query(&value, m) : registry_value_info(&value, m);
    }
    return m->op == IndexValue ? 259 : 2;
}
