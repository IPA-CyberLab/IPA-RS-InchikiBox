// A bounded, process-local device information set. Neither the public
// handle nor the two Reserved values contain a guest or host address.
enum {
    SetupBase = 0x36000000,
    SetupEnd = 0x37000000,
    SetupSets = 16,
    SetupDefault = 1,
    SetupPresent = 2,
    SetupAll = 4,
    SetupProfile = 8,
    SetupInterface = 16,
    SetupNoClass = 0xe0000200u,
    SetupMismatch = 0xe0000201u,
    SetupMissing = 0xe000020bu,
    SetupNoSelection = 0xe0000211u,
    SetupNoInterface = 0xe0000225u,
    SetupBadBuffer = 1784,
    SetupFace = CmDevice + 1,
    SetupStruct = 32
};
typedef struct {
    unsigned token;
    int associated;
    unsigned selected;
    // Nonzero serials establish insertion order. Reopening a deleted
    // element must not make any of its former SP_*_DATA tokens valid.
    u64 serial[SetupFace + 1];
    ComGuid class_id, interface_id;
} DeviceSet;
static DeviceSet setup_sets[SetupSets];
static unsigned setup_next = SetupBase;
static u64 setup_sequence;
static const ComGuid setup_null;
static const ComGuid *setup_guid(const DeviceSet *set, unsigned member) {
    return member == SetupFace  ? &set->interface_id
           : member == CmDevice ? &setup_class
                                : &setup_null;
}
static void setup_add(DeviceSet *set, unsigned member) {
    if (!set->serial[member])
        set->serial[member] = ++setup_sequence;
}
static DeviceSet *find_device_set(u64 handle) {
    for (unsigned i = 0; i < SetupSets; ++i)
        if (handle && setup_sets[i].token == handle)
            return &setup_sets[i];
    return 0;
}
static u64 setup_failure(u32 code) {
    error(code);
    return ~0ul;
}
static u64 create_device_set(unsigned id, const u64 *a) {
    int extended =
        id == ApiSetupDiCreateDeviceInfoListExW || id == ApiSetupDiCreateDeviceInfoListExA;
    if (extended && a[3])
        return setup_failure(87);
    if (extended && a[2])
        return setup_failure(50); // Local lists only.
    int empty = extended || id == ApiSetupDiCreateDeviceInfoList;
    unsigned flags = empty ? 0 : (u32)a[3];
    int all = !!(flags & SetupAll), interfaces = !!(flags & SetupInterface);
    if (flags & ~(SetupDefault | SetupPresent | SetupAll | SetupProfile | SetupInterface) ||
        (!interfaces && (flags & SetupDefault)) || (!empty && !all && !a[0]))
        return setup_failure(87);
    if (a[empty ? 1 : 2])
        return setup_failure(50); // No interactive setup UI.
    DeviceSet set = {0};
    if (a[0] && !all)
        memcpy(set.class_id.data, access_at(a[0], 16, R), 16);
    set.associated = a[0] && !all && !interfaces;
    if (!empty && interface_snapshot(&set.interface_id)) {
        unsigned stride = id == ApiSetupDiGetClassDevsW ? 2 : 1;
        int match = !a[1] || config_text_is(a[1], stride, u"ROOT") ||
                    (interfaces && config_text_is(a[1], stride, pnp_instance));
        const ComGuid *target = interfaces ? &set.interface_id : &setup_class;
        // This bus has no designated default interface and a single
        // active hardware profile. There are no nonpresent devices.
        if (match && !(flags & SetupDefault) && (all || interface_equal(target, &set.class_id))) {
            setup_add(&set, CmDevice);
            if (interfaces)
                setup_add(&set, SetupFace);
        }
    }
    for (unsigned i = 0; i < SetupSets && setup_next < SetupEnd; ++i) {
        if (!setup_sets[i].token) {
            set.token = setup_next;
            setup_next += 4;
            setup_sets[i] = set;
            return set.token;
        }
    }
    return setup_failure(8);
}
static u32 setup_input(const DeviceSet *set, u64 address, int interface, unsigned *out) {
    if (!address)
        return 87;
    if (load(address, 4) != SetupStruct)
        return interface ? SetupBadBuffer : 87;
    const u8 *p = access_at(address, SetupStruct, R);
    unsigned value = decode(p + 20, 4);
    if (interface ? value != 1 : (value != CmDevice && value != CmRoot))
        return 87;
    unsigned member = interface ? SetupFace : value;
    ComGuid id;
    memcpy(id.data, p + 4, 16);
    if (!set->serial[member] || !interface_equal(&id, setup_guid(set, member)) ||
        decode(p + 24, 8) != set->serial[member])
        return 87;
    if (out)
        *out = member;
    return 0;
}
static int setup_output(const DeviceSet *set, u64 address, unsigned member) {
    if (!address || load(address, 4) != SetupStruct)
        return error(SetupBadBuffer);
    u8 *p = access_at(address, SetupStruct, W);
    memcpy(p + 4, setup_guid(set, member)->data, 16);
    encode(p + 20, 4, member == SetupFace ? 1 : member); // SPINT_ACTIVE or DevInst
    encode(p + 24, 8, set->serial[member]);
    return 1;
}
static int setup_list_detail(const DeviceSet *set, u64 address, unsigned stride) {
    // SP_MAX_MACHINENAME_LENGTH = MAX_PATH + 3. HANDLE is 8-byte aligned.
    unsigned bytes = (32 + 263 * stride + 7) & ~7u;
    if (!address || load(address, 4) != bytes)
        return error(SetupBadBuffer);
    u8 *p = access_at(address, bytes, W);
    memcpy(p + 4, set->associated ? set->class_id.data : setup_null.data, 16);
    encode(p + 24, 8, 0);
    encode(p + 32, stride, 0);
    return 1;
}
static int setup_open(DeviceSet *set, const u64 *a, unsigned stride, int interface) {
    unsigned member;
    ComGuid id;
    if (interface) {
        if (!a[1])
            return error(87);
        if ((u32)a[2] & ~1u)
            return error(1004);
        if (((u32)a[2] && !set->serial[CmDevice]) || !interface_snapshot(&id))
            return error(SetupNoInterface);
        u16 path[PnpUnits + 1];
        pnp_name(&id, 0, path);
        if (!config_text_is(a[1], stride, path))
            return error(SetupNoInterface);
        member = CmDevice;
    } else {
        if ((u32)a[3] & ~6u)
            return error(1004);
        if (a[2] || (u32)a[3])
            return error(50); // No install UI, driver lists or cancel-remove operation.
        if (!a[1] || !load(a[1], stride) || config_text_is(a[1], stride, cm_root))
            member = CmRoot;
        else if (config_text_is(a[1], stride, pnp_instance) && interface_snapshot(&id))
            member = CmDevice;
        else
            return error(SetupMissing);
    }
    if (set->associated && !interface_equal(&set->class_id, setup_guid(set, member)))
        return error(SetupMismatch);
    // The successful open survives an invalid optional output buffer.
    setup_add(set, member);
    if (interface) {
        set->interface_id = id;
        member = SetupFace;
        setup_add(set, member);
    }
    u64 output = a[interface ? 3 : 4];
    return !output || setup_output(set, output, member);
}
static int setup_edit(DeviceSet *set, unsigned id, u64 input) {
    int interface = id == ApiSetupDiDeleteDeviceInterfaceData;
    unsigned member;
    u32 status = setup_input(set, input, interface, &member);
    if (status)
        return error(status);
    if (id == ApiSetupDiSetSelectedDevice)
        set->selected = member;
    else {
        if (set->selected == member)
            set->selected = 0;
        if (member == CmDevice)
            set->serial[SetupFace] = 0;
        set->serial[member] = 0;
    }
    return 1;
}
static int enumerate_device(const DeviceSet *set, unsigned index, u64 dest) {
    unsigned first = CmDevice, second = CmRoot;
    if (set->serial[CmRoot] &&
        (!set->serial[CmDevice] || set->serial[CmRoot] < set->serial[CmDevice])) {
        first = CmRoot;
        second = CmDevice;
    }
    unsigned member = index ? second : first;
    if (index > 1 || !set->serial[member])
        return error(259);
    return setup_output(set, dest, member);
}
static int enumerate_interface(const DeviceSet *set, const u64 *a) {
    unsigned member = CmDevice;
    if (a[1]) {
        u32 status = setup_input(set, a[1], 0, &member);
        if (status)
            return error(status);
    }
    if (!a[2])
        return error(87);
    ComGuid query;
    memcpy(query.data, access_at(a[2], 16, R), 16);
    if (member != CmDevice || (u32)a[3] || !set->serial[SetupFace] ||
        !interface_equal(&query, &set->interface_id))
        return error(259);
    return setup_output(set, a[4], SetupFace);
}
static int setup_detail(const DeviceSet *set, const u64 *a, unsigned stride) {
    u32 status = setup_input(set, a[1], 1, 0);
    if (status)
        return error(status);
    unsigned room = a[3];
    // Both Win64 ABIs have cbSize=8 and the variable string at offset 4.
    if ((!a[2] && room) || (a[2] && room < 8))
        return error(87);
    if (a[2] && load(a[2], 4) != 8)
        return error(SetupBadBuffer);
    if (a[5] && !setup_output(set, a[5], CmDevice))
        return 0;
    unsigned need = 4 + stride * (PnpUnits + 1);
    if (a[4])
        save(a[4], 4, need);
    if (room < need)
        return error(122);
    u16 path[PnpUnits + 1];
    pnp_name(&set->interface_id, 0, path);
    device_text(a[2] + 4, stride, path, PnpUnits + 1);
    return 1;
}
static int setup_instance(const DeviceSet *set, const u64 *a, unsigned stride) {
    unsigned member;
    u32 status = setup_input(set, a[1], 0, &member);
    if (status)
        return error(status);
    int root = member == CmRoot;
    unsigned room = a[3], count = root ? sizeof cm_root / 2 : sizeof pnp_instance / 2;
    if (!a[2] && room)
        return error(87);
    if (a[4])
        save(a[4], 4, count);
    if (room < count)
        return error(122);
    device_text(a[2], stride, root ? cm_root : pnp_instance, count);
    return 1;
}
static int setup_property(const DeviceSet *set, const u64 *a, int wide) {
    unsigned member;
    u32 status = setup_input(set, a[1], 0, &member);
    if (status || (!a[4] && (u32)a[5]))
        return error(status ? status : 87);
    DeviceValue v;
    if (member == CmRoot || !device_value(a[2], wide, &v))
        return error(13); // ERROR_INVALID_DATA
    return copy_device_value(&v, a[3], a[4], a[5], a[6]) || error(122);
}
static int setup_typed_property(const DeviceSet *set, const u64 *a, int list, int interface) {
    // Property queries on an empty set reject the token even when
    // its size is zero. This is separate from interface detail buffers.
    if (interface && !set->serial[SetupFace])
        return error(87);
    unsigned member;
    u32 status = setup_input(set, a[1], interface, &member);
    if (status)
        return error(status);
    if ((u32)a[list ? 5 : 7])
        return error(1004); // ERROR_INVALID_FLAGS
    u64 dest = a[list ? 2 : 4];
    unsigned room = a[list ? 3 : 5];
    if (!dest && room)
        return error(SetupBadBuffer);
    BusProperties properties;
    PnpFields fields;
    if (interface) {
        ComGuid id;
        // The set holds a stable identity. Values can change during I/O.
        if (!interface_read(&id, &fields) || !interface_equal(&id, &set->interface_id))
            return error(1168);
        properties = interface_properties(&set->interface_id, 1, &fields);
    } else {
        int root = member == CmRoot;
        if (!root)
            fetch_node_fields(&fields);
        properties = node_properties(root, &fields);
    }
    if (list)
        return device_key_list(properties, dest, room, a[4]) || error(122);
    if (!a[2] || !a[3])
        return error(87);
    int prop = device_key(a[2], properties);
    if (prop < 0)
        return error(prop == KeyInvalid ? 0xe0000209u : 1168);
    DeviceValue v;
    typed_device_value(prop, properties, &v);
    return copy_device_value(&v, a[3], dest, room, a[6]) || error(122);
}
static u64 setup_api(unsigned id, const u64 *a) {
    if (id == ApiSetupDiCreateDeviceInfoList || id == ApiSetupDiCreateDeviceInfoListExW ||
        id == ApiSetupDiCreateDeviceInfoListExA || id == ApiSetupDiGetClassDevsW ||
        id == ApiSetupDiGetClassDevsA)
        return create_device_set(id, a);
    DeviceSet *set = find_device_set(a[0]);
    if (!set)
        return error(6);
    switch (id) {
    case ApiSetupDiGetDeviceInfoListDetailW:
    case ApiSetupDiGetDeviceInfoListDetailA:
        return setup_list_detail(set, a[1], id == ApiSetupDiGetDeviceInfoListDetailW ? 2 : 1);
    case ApiSetupDiOpenDeviceInfoW:
    case ApiSetupDiOpenDeviceInfoA:
        return setup_open(set, a, id == ApiSetupDiOpenDeviceInfoW ? 2 : 1, 0);
    case ApiSetupDiOpenDeviceInterfaceW:
    case ApiSetupDiOpenDeviceInterfaceA:
        return setup_open(set, a, id == ApiSetupDiOpenDeviceInterfaceW ? 2 : 1, 1);
    case ApiSetupDiGetSelectedDevice:
        return set->selected ? setup_output(set, a[1], set->selected) : error(SetupNoSelection);
    case ApiSetupDiSetSelectedDevice:
    case ApiSetupDiDeleteDeviceInfo:
    case ApiSetupDiDeleteDeviceInterfaceData:
        return setup_edit(set, id, a[1]);
    case ApiSetupDiGetDeviceInfoListClass:
        if (!a[1])
            return error(87);
        if (!set->associated)
            return error(SetupNoClass);
        memcpy(access_at(a[1], 16, W), set->class_id.data, 16);
        return 1;
    case ApiSetupDiEnumDeviceInfo:
        return enumerate_device(set, a[1], a[2]);
    case ApiSetupDiEnumDeviceInterfaces:
        return enumerate_interface(set, a);
    case ApiSetupDiGetDeviceInterfaceDetailW:
    case ApiSetupDiGetDeviceInterfaceDetailA:
        return setup_detail(set, a, id == ApiSetupDiGetDeviceInterfaceDetailW ? 2 : 1);
    case ApiSetupDiGetDevicePropertyW:
    case ApiSetupDiGetDevicePropertyKeys:
        return setup_typed_property(set, a, id == ApiSetupDiGetDevicePropertyKeys, 0);
    case ApiSetupDiGetDeviceInterfacePropertyW:
    case ApiSetupDiGetDeviceInterfacePropertyKeys:
        return setup_typed_property(set, a, id == ApiSetupDiGetDeviceInterfacePropertyKeys, 1);
    case ApiSetupDiGetDeviceRegistryPropertyW:
    case ApiSetupDiGetDeviceRegistryPropertyA:
        return setup_property(set, a, id == ApiSetupDiGetDeviceRegistryPropertyW);
    case ApiSetupDiGetDeviceInstanceIdW:
    case ApiSetupDiGetDeviceInstanceIdA:
        return setup_instance(set, a, id == ApiSetupDiGetDeviceInstanceIdW ? 2 : 1);
    case ApiSetupDiDestroyDeviceInfoList:
        memset(set, 0, sizeof *set);
        return 1;
    default:
        fail("unsupported SetupAPI operation", id);
    }
}
