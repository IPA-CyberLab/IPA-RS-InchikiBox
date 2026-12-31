// CFGMGR32 returns CONFIGRET, independent of the Win32 last-error slot.
// A snapshot contains no guest pointer, host device or physical machine ID.
enum { CmPointer = 3, CmFlags = 4, CmSmall = 26, CmNoInterface = 55 };
static int interface_read(ComGuid *id, PnpFields *fields) {
    if (!pnp_mode)
        return 0;
    Message m = {.op = QueryInterfaceClass, .n = fields ? PnpFieldQuery : sizeof id->data};
    if (!rpc(&m) || m.n < sizeof id->data ||
        (fields ? !unpack_pnp_fields(fields, m.data + sizeof id->data, m.n - sizeof id->data)
                : m.n != sizeof id->data))
        fail("PnP class query", m.n);
    memcpy(id->data, m.data, sizeof id->data);
    return !!m.value;
}
static int interface_snapshot(ComGuid *id) {
    return interface_read(id, 0);
}
// Identifiers are session-local tokens for the virtual root and its one
// child. No host hardware identifiers enter a PE or an RPC response.
enum { CmNoNode = 13, CmRoot = 1, CmDevice = 2 };
static int config_text_is(u64 p, unsigned stride, const u16 *wanted) {
    for (unsigned i = 0;; ++i) {
        unsigned a = load(p + i * stride, stride);
        if (fold_ascii_name(a) != fold_ascii_name(wanted[i]))
            return 0;
        if (!a)
            return 1;
    }
}
// Every machine-generated identifier is in the ASCII subset of CP932.
static void device_text(u64 p, unsigned stride, const u16 *text, unsigned count) {
    if (!count)
        return;
    u8 *out = access_at(p, stride * count, W);
    for (unsigned i = 0; i < count; ++i)
        encode(out + i * stride, stride, text[i]);
}
static u32 locate_node(const u64 *a, unsigned stride) {
    if (!a[0])
        return CmPointer;
    if ((u32)a[2] & ~1u)
        return CmFlags;
    unsigned id;
    if (!a[1] || !load(a[1], stride) || config_text_is(a[1], stride, cm_root))
        id = CmRoot;
    else {
        ComGuid guid;
        if (!config_text_is(a[1], stride, pnp_instance) || !interface_snapshot(&guid))
            return CmNoNode;
        id = CmDevice;
    }
    save(a[0], 4, id);
    return 0;
}
static u32 config_relative(unsigned id, const u64 *a) {
    if (!a[0])
        return CmPointer;
    if ((u32)a[2])
        return CmFlags;
    ComGuid guid;
    unsigned node = a[1];
    if (!interface_snapshot(&guid))
        return CmNoNode;
    if (id == ApiCM_Get_Parent && node == CmDevice)
        save(a[0], 4, CmRoot);
    else if (id == ApiCM_Get_Child && node == CmRoot)
        save(a[0], 4, CmDevice);
    else
        return CmNoNode;
    return 0;
}
static u32 config_node(unsigned id, const u64 *a) {
    if (id == ApiCM_Locate_DevNodeW || id == ApiCM_Locate_DevNodeA)
        return locate_node(a, id == ApiCM_Locate_DevNodeW ? 2 : 1);
    if (id == ApiCM_Get_Parent || id == ApiCM_Get_Child || id == ApiCM_Get_Sibling)
        return config_relative(id, a);
    int status = id == ApiCM_Get_DevNode_Status;
    int size = id == ApiCM_Get_Device_ID_Size;
    unsigned node = a[status ? 2 : size ? 1 : 0];
    u64 output = a[status || size ? 0 : 1];
    if (!output || (status && !a[1]))
        return CmPointer;
    if ((u32)a[size ? 2 : 3])
        return CmFlags;
    ComGuid guid;
    if (node != CmRoot && (node != CmDevice || !interface_snapshot(&guid)))
        return CmNoNode;
    if (status) {
        // DN_ROOT_ENUMERATED, DN_DRIVER_LOADED, DN_STARTED. Only the
        // synthetic root enumerates children (DN_ENUM_LOADED).
        save(a[0], 4, node == CmRoot ? 0xf : 0xb);
        save(a[1], 4, 0);
        return 0;
    }
    unsigned count = node == CmRoot ? sizeof cm_root / 2 : sizeof pnp_instance / 2;
    if (size) {
        save(output, 4, count - 1);
        return 0;
    }
    unsigned n = (u32)a[2] < count ? (u32)a[2] : count;
    device_text(output, id == ApiCM_Get_Device_IDW ? 2 : 1, node == CmRoot ? cm_root : pnp_instance,
                n);
    return n == count ? 0 : CmSmall;
}
static u32 config_property(const u64 *a, int wide) {
    if (!a[4])
        return CmPointer;
    if ((u32)a[5])
        return CmFlags;
    // CM_DRP_* starts at 1. SPDRP_* starts at zero.
    unsigned prop = (u32)a[1] - 1;
    if (prop >= BusPropertyLimit || prop == 3 || prop == 5 || prop == 6)
        return 53; // CR_INVALID_PROPERTY
    if ((u32)a[0] == CmRoot)
        return 37; // CR_NO_SUCH_VALUE
    ComGuid guid;
    if ((u32)a[0] != CmDevice || !interface_snapshot(&guid))
        return CmNoNode;
    DeviceValue v;
    if (!device_value(prop, wide, &v))
        return 37;
    unsigned room = load(a[4], 4);
    return copy_device_value(&v, a[2], a[3], room, a[4]) ? 0 : CmSmall;
}
static u32 config_typed_property(const u64 *a, int list, int interface) {
    u64 bytes = a[list ? 2 : 4];
    u64 dest = a[list ? 1 : 3];
    if (!bytes || (interface && !a[0]) || (!list && (!a[1] || !a[2])))
        return CmPointer;
    if ((u32)a[list ? 3 : 5])
        return CmFlags;
    unsigned room = load(bytes, 4);
    if (!dest && room)
        return CmPointer;
    ComGuid guid;
    BusProperties properties;
    PnpFields fields;
    if (interface) {
        // Resolve only the exact user path issued by this session. No host
        // device is involved and the private kernel alias is not a user name.
        int active = interface_read(&guid, &fields);
        if (!active) {
            save(bytes, 4, 0);
            return CmNoInterface;
        }
        u16 path[PnpUnits + 1] = {0};
        pnp_name(&guid, 0, path);
        if (!config_text_is(a[0], 2, path)) {
            save(bytes, 4, 0);
            return CmNoInterface;
        }
        properties = interface_properties(&guid, active, &fields);
    } else {
        int root = (u32)a[0] == CmRoot;
        if (!root) {
            if ((u32)a[0] != CmDevice || !pnp_mode)
                return CmNoNode;
            fetch_node_fields(&fields);
        }
        properties = node_properties(root, &fields);
    }
    if (list)
        return device_key_list(properties, dest, room, bytes) ? 0 : CmSmall;
    int prop = device_key(a[1], properties);
    if (prop < 0)
        return prop == KeyInvalid ? 53 : 37;
    DeviceValue v;
    typed_device_value(prop, properties, &v);
    return copy_device_value(&v, a[2], dest, room, bytes) ? 0 : CmSmall;
}
#include "cmlists.h"
static u32 config_manager(unsigned id, const u64 *a) {
    if (id == ApiCM_Enumerate_Classes)
        return cm_classes(a);
    if (id == ApiCM_Enumerate_EnumeratorsW || id == ApiCM_Enumerate_EnumeratorsA)
        return cm_enumerators(a, id == ApiCM_Enumerate_EnumeratorsW ? 2 : 1);
    if (id >= ApiCM_Get_Device_ID_List_SizeW && id <= ApiCM_Get_Device_ID_ListA)
        return cm_ids(id, a);
    if (id == ApiCM_Get_DevNode_PropertyW || id == ApiCM_Get_DevNode_Property_Keys)
        return config_typed_property(a, id == ApiCM_Get_DevNode_Property_Keys, 0);
    if (id == ApiCM_Get_Device_Interface_PropertyW ||
        id == ApiCM_Get_Device_Interface_Property_KeysW)
        return config_typed_property(a, id == ApiCM_Get_Device_Interface_Property_KeysW, 1);
    if (id == ApiCM_Get_DevNode_Registry_PropertyW || id == ApiCM_Get_DevNode_Registry_PropertyA)
        return config_property(a, id == ApiCM_Get_DevNode_Registry_PropertyW);
    if (id >= ApiCM_Locate_DevNodeW && id <= ApiCM_Get_Sibling)
        return config_node(id, a);
    int size =
        id == ApiCM_Get_Device_Interface_List_SizeW || id == ApiCM_Get_Device_Interface_List_SizeA;
    unsigned stride =
        id == ApiCM_Get_Device_Interface_List_SizeW || id == ApiCM_Get_Device_Interface_ListW ? 2
                                                                                              : 1;
    u64 out = size ? a[0] : a[2];
    if (!out || !a[size] || (!size && !(u32)a[3]))
        return CmPointer;
    if ((u32)a[size ? 3 : 4] & ~1u)
        return CmFlags;
    ComGuid query, found;
    memcpy(query.data, access_at(a[size], sizeof query.data, R), sizeof query.data);
    u64 instance = a[1 + size];
    int present =
        (!instance || !load(instance, stride) || config_text_is(instance, stride, pnp_instance)) &&
        interface_snapshot(&found) && interface_equal(&query, &found);
    // One final list terminator in addition to the string's own terminator.
    unsigned count = present ? PnpUnits + 2 : 1;
    if (size)
        save(out, 4, count);
    else {
        if ((u32)a[3] < count)
            return CmSmall;
        u16 text[PnpUnits + 2] = {0};
        if (present)
            pnp_name(&found, 0, text);
        // Only the returned list is defined. The spare bytes after
        // an empty list differed between two Windows observations.
        device_text(out, stride, text, count);
    }
    return 0;
}
