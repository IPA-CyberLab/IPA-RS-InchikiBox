// Only the virtual tree is visible. Configuration Manager reports string
// sizes in characters for both entry points, including a final list NUL.
#include "guidparse.h"
enum {
    CmNoValue = 37,
    CmNotImplemented = 52,
    CmEnum = 1,
    CmService = 2,
    CmEject = 4,
    CmRemoval = 8,
    CmPower = 16,
    CmBus = 32,
    CmNoCreate = 0x10000040u,
    CmTransport = 128,
    CmPresent = 256,
    CmClass = 512,
};
static const u16 cm_tree_enum[] = u"HTREE";
static const u16 cm_device_enum[] = u"ROOT";
static u32 cm_classes(const u64 *a) {
    if (!a[1])
        return CmPointer;
    if ((u32)a[2] > 1)
        return CmFlags;
    ComGuid id;
    if ((u32)a[0] || !interface_snapshot(&id))
        return CmNoValue;
    memcpy(access_at(a[1], 16, W), (u32)a[2] ? id.data : setup_class.data, 16);
    return 0;
}
static u32 cm_enumerators(const u64 *a, unsigned stride) {
    if (!a[1] || !a[2])
        return CmPointer;
    if ((u32)a[3])
        return CmFlags;
    ComGuid id;
    unsigned index = a[0];
    if (index > 1 || (index && !interface_snapshot(&id)))
        return CmNoValue;
    unsigned need = index ? sizeof cm_device_enum / 2 : sizeof cm_tree_enum / 2;
    unsigned room = load(a[2], 4);
    save(a[2], 4, need);
    if (room < need)
        return CmSmall;
    device_text(a[1], stride, index ? cm_device_enum : cm_tree_enum, need);
    return 0;
}
static int cm_class_filter(u64 filter, unsigned stride, ComGuid *guid) {
    u8 text[ComGuidChars * 2];
    for (unsigned i = 0; i < ComGuidChars; ++i) {
        unsigned c = load(filter + i * stride, stride);
        if (!c)
            return 0;
        encode(text + 2 * i, 2, c);
    }
    return !load(filter + ComGuidChars * stride, stride) && com_parse_id(text, sizeof text, guid);
}
static u32 cm_id_filter(u64 filter, unsigned stride, unsigned flags, unsigned *matches) {
    // The synthetic root and child are both present. There is no list of
    // phantom devices, and a query must never create a real service node.
    unsigned kind = flags & ~CmPresent;
    if (kind & CmNoCreate) {
        if (kind != (CmService | CmNoCreate))
            return CmFlags;
    } else if (kind & (kind - 1))
        return CmFlags;
    if (kind & ~(CmEnum | CmService | CmEject | CmRemoval | CmPower | CmBus | CmNoCreate |
                 CmTransport | CmClass))
        return CmFlags;
    if (kind && !filter)
        return CmPointer;
    ComGuid id;
    unsigned live = interface_snapshot(&id) ? CmDevice : 0;
    switch (kind) {
    case 0:
        *matches = CmRoot | live;
        return 0;
    case CmEnum:
        if (config_text_is(filter, stride, cm_tree_enum) ||
            config_text_is(filter, stride, u"HTREE\\ROOT"))
            *matches = CmRoot;
        else if (config_text_is(filter, stride, cm_device_enum) ||
                 config_text_is(filter, stride, device_strings[BusHardware].text))
            *matches = live;
        return 0;
    case CmBus:
        if (config_text_is(filter, stride, cm_root))
            *matches = live;
        else if (!live || !config_text_is(filter, stride, pnp_instance))
            return CmNoNode;
        return 0;
    case CmClass:
        if (!cm_class_filter(filter, stride, &id))
            return 31; // CR_INVALID_DATA
        if (interface_equal(&id, &setup_class))
            *matches = live;
        return 0;
    default:
        return CmNotImplemented;
    }
}
static u32 cm_ids(unsigned id, const u64 *a) {
    int size = id == ApiCM_Get_Device_ID_List_SizeW || id == ApiCM_Get_Device_ID_List_SizeA;
    unsigned stride =
        id == ApiCM_Get_Device_ID_List_SizeW || id == ApiCM_Get_Device_ID_ListW ? 2 : 1;
    u64 dest = size ? a[0] : a[1];
    if (!dest || (!size && !(u32)a[2]))
        return CmPointer;
    unsigned matches = 0;
    u32 result = cm_id_filter(a[size], stride, a[size ? 2 : 3], &matches);
    if (result)
        return result;
    unsigned root = matches & CmRoot ? sizeof cm_root / 2 : 0;
    unsigned device = matches & CmDevice ? sizeof pnp_instance / 2 : 0;
    unsigned need = root + device + 1;
    if (size)
        save(dest, 4, need);
    else {
        if ((u32)a[2] < need)
            return CmSmall;
        u16 text[sizeof cm_root / 2 + sizeof pnp_instance / 2 + 1];
        if (root)
            memcpy(text, cm_root, sizeof cm_root);
        if (device)
            memcpy(text + root, pnp_instance, sizeof pnp_instance);
        text[need - 1] = 0;
        device_text(dest, stride, text, need);
    }
    return 0;
}
