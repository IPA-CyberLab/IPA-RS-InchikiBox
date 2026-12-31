// A private two-level WDM stack. Only the FDO runs guest code. The PDO
// represents one resource-free device owned by this session's virtual bus.
// These helpers never deal in host pointers supplied by the interpreter.
enum {
    PnpEntry,
    PnpAdding,
    PnpStarting,
    PnpOnline,
    PnpRemoving,
    PnpRemoved,
    PnpStartDevice = 0,
    PnpRemoveDevice = 2
};
static void fetch_node_fields(PnpFields *out) {
    Message m = {.op = QueryNodeFields, .n = PnpFieldBytes};
    if (!rpc(&m) || !unpack_pnp_fields(out, m.data, m.n))
        fail("PnP node property query", m.n);
}
static void pnp_entry(void) {
    fetch_node_fields(&driver.node);
    save(KDRIVER + 48, 8, KDRVEXT);
    save(KDRVEXT, 8, KDRIVER);
    save(KPDO, 2, 3);
    save(KPDO + 2, 2, 0x150);
    save(KPDO + 48, 4, BusPdoExclusive ? 8 : 0); // This session's PDO enforces exclusive opens.
    save(KPDO + 52, 4, BusPdoFlags);
    save(KPDO + 72, 4, BusPdoType); // FILE_DEVICE_UNKNOWN
    save(KPDO + 76, 1, 1);
}
static int pnp_owns_name(u64 desc) {
    if (!desc || !driver.registered || load(desc, 2) != PnpBytes || load(desc + 2, 2) < PnpBytes ||
        !load(desc + 8, 8))
        return 0;
    u16 text[PnpUnits + 1];
    pnp_name(&driver.interface_class, 1, text);
    return pnp_equal(access_at(load(desc + 8, 8), PnpBytes, R), text, PnpUnits);
}
static u32 pnp_register(const u64 *a) {
    if (a[0] != KPDO || !a[1] || !a[3])
        return 0xc000000d;
    if (!driver.attached || driver.phase != PnpAdding || a[2])
        return 0xc00000bb;
    // Only one interface and one outstanding string allocation.
    if (driver.allocated)
        return 0xc000009a;
    ComGuid id;
    memcpy(id.data, access_at(a[1], 16, R), 16);
    if (driver.registered && !interface_equal(&id, &driver.interface_class))
        return 0xc00000bb;
    access_at(a[3], 16, W);
    u32 result = driver.registered ? 0x40000000 : 0;
    driver.registered = driver.allocated = 1;
    driver.interface_class = id;
    u16 text[PnpUnits + 1];
    pnp_name(&id, 1, text);
    memcpy(access_at(KINTERFACE, sizeof text, W), text, sizeof text);
    init_string(a[3], KINTERFACE);
    return result;
}
static u32 pnp_enable(const u64 *a) {
    if (!pnp_owns_name(a[0]))
        return 0xc0000034;
    unsigned enable = !!(u8)a[1];
    if ((enable && (driver.phase != PnpStarting || !driver.forwarded)) ||
        (!enable && driver.phase != PnpRemoving) || driver.completed || !driver.attached)
        return 0xc0000010;
    if (enable == driver.enabled)
        return enable ? 0x40000000 : 0xc0000034;
    driver.enabled = enable;
    return 0;
}
// The two bus operations implemented here have no resources or payload.
// START copies the caller's location down, waits for the lower result and
// gives completion back to the FDO. REMOVE consumes the skipped location.
static u64 pnp_forward(unsigned id, const u64 *a) {
    int start = id == ApiIoForwardIrpSynchronously;
    unsigned minor = start ? PnpStartDevice : PnpRemoveDevice;
    unsigned index = start ? 2 : 3;
    u64 top = KLOCATION + 0x48;
    if (!driver.attached || !driver.active || driver.completed || driver.forwarded ||
        driver.phase != (start ? PnpStarting : PnpRemoving) || a[0] != KPDO || a[1] != KIRP ||
        load(KIRP + 66, 1) != 2 || load(KIRP + 67, 1) != index ||
        load(KIRP + 184, 8) != top + (start ? 0 : 0x48) || load(top, 1) != IrpPnp ||
        load(top + 1, 1) != minor || load(top + 40, 8) != KDEVICE || load(top + 48, 8) ||
        load(top + 56, 8) || load(KIRP + 56, 8))
        fail("invalid PnP forwarding or stack location", id);
    u64 lower = start ? KLOCATION : top;
    if (start) {
        if (load(top + 8, 8) || load(top + 16, 8))
            fail("unexpected virtual bus resources", id);
        memcpy(access_at(lower, 56, W), access_at(top, 56, R), 56);
        save(lower + 3, 1, 0);
    } else if (driver.enabled)
        fail("remove while interface enabled", id);
    save(lower + 40, 8, KPDO);
    save(KIRP + 184, 8, lower);
    save(KIRP + 67, 1, index - 1);
    save(KIRP + 48, 4, 0);
    driver.forwarded = 1;
    if (start) {
        save(KIRP + 184, 8, top);
        save(KIRP + 67, 1, 2);
        return 1;
    }
    driver.status = driver.information = 0;
    driver.completed = 1;
    return 0;
}
static u32 pnp_property(const u64 *a) {
    // DEVICE_REGISTRY_PROPERTY is a distinct WDM enumeration.
    static const u8 properties[] = {
        [0] = BusDescription + 1, [1] = BusHardware + 1,  [2] = BusCompatible + 1,
        [5] = BusClass + 1,       [6] = BusClassGuid + 1, [8] = BusManufacturer + 1,
        [9] = BusFriendly + 1,    [10] = BusLocation + 1, [15] = BusEnumerator + 1};
    if (a[0] != KPDO || driver.phase == PnpEntry || driver.phase == PnpRemoved || !a[4] ||
        (!a[3] && (u32)a[2]))
        return 0xc000000d;
    unsigned index = a[1];
    DeviceValue v;
    if (index >= sizeof properties || !properties[index] ||
        !device_value(properties[index] - 1, 1, &v))
        return 0xc00000f0; // STATUS_INVALID_PARAMETER_2
    return copy_device_value(&v, 0, a[3], a[2], a[4]) ? 0 : 0xc0000023;
}
static u32 pnp_list(const u64 *a) {
    if (!a[0] || (a[1] && a[1] != KPDO) || (u32)a[2] > 1 || !a[3])
        return 0xc000000d;
    ComGuid requested;
    memcpy(requested.data, access_at(a[0], 16, R), 16);
    access_at(a[3], 8, W);
    int found = driver.registered && (driver.enabled || (u32)a[2]) &&
                interface_equal(&requested, &driver.interface_class);
    // A matching path has a terminator plus the list terminator. The
    // documented empty result consists of just one UTF-16 NUL.
    _Static_assert(PnpBytes + 4 <= KernelSlotBytes, "interface list capacity");
    u64 result = kernel_allocate(found ? PnpBytes + 4 : 2, 0);
    if (!result)
        return 0xc000009a;
    if (found) {
        u16 text[PnpUnits + 1];
        pnp_name(&requested, 1, text);
        memcpy(access_at(result, PnpBytes, W), text, PnpBytes);
    }
    save(a[3], 8, result);
    return 0;
}
static u32 pnp_typed_property(const u64 *a, int interface) {
    if (!a[0] || driver.phase == PnpEntry || driver.phase == PnpRemoved || !a[1] || (u32)a[3] ||
        (!a[5] && (u32)a[4]) || !a[6] || !a[7])
        return 0xc000000d;
    if (interface) {
        if (!pnp_owns_name(a[0]))
            return 0xc0000034;
        if ((u32)a[2] == 0x400 || (u32)a[2] == 0x800)
            return 0xc0000001;
    } else if (a[0] != KPDO)
        return 0xc000000d;
    if ((u32)a[2] && (u32)a[2] != 0x411)
        return 0xc00000bb; // The bus has only neutral and Japanese data.
    BusProperties properties =
        interface ? interface_properties(&driver.interface_class, driver.enabled, &driver.fields)
                  : node_properties(0, &driver.node);
    int prop = device_key(a[1], properties);
    if (prop < 0)
        return prop == KeyInvalid ? 0xc000000d : interface ? 0xc0000002 : 0xc0000034;
    DeviceValue v;
    typed_device_value(prop, properties, &v);
    if (!copy_device_value(&v, 0, a[5], a[4], a[6]))
        return 0xc0000023;
    save(a[7], 4, v.type);
    return 0;
}
// Interface values are volatile. On Windows 8 and later both supported
// flags persist PDO properties. Publish a complete candidate before changing
// the driver's copy so that a rejected write leaves both views intact.
static u32 pnp_set_property(const u64 *a, int interface) {
    if (!a[0] || !a[1] || driver.phase == PnpEntry || driver.phase == PnpRemoved)
        return 0xc000000d;
    if (interface) {
        if (!pnp_owns_name(a[0]))
            return 0xc0000034;
    } else if (a[0] != KPDO || driver.phase == PnpRemoving)
        return 0xc000000d;
    if ((u32)a[2] == 0x400 || (u32)a[2] == 0x800)
        return 0xc0000001;
    if ((u32)a[2] || (u32)a[3] > (interface ? 0u : 1u))
        return 0xc00000bb;
    if (driver.phase == PnpOnline && (!driver.active || driver.completed))
        return 0xc0000010;
    const u8 *key = access_at(a[1], PnpFieldKey, R);
    if (!custom_field_key(key))
        return 0xc0000002;
    PnpFields *target = interface ? &driver.fields : &driver.node;
    PnpFields next = *target, *fields = &next;
    unsigned index = find_pnp_field(fields, key);
    u32 type = a[4], n = a[5];
    if (!a[6]) {
        if (n)
            return 0xc000000d;
        if (index == fields->count)
            return 0xc0000034;
        --fields->count;
        for (unsigned i = index; i < fields->count; i++)
            fields->values[i] = fields->values[i + 1];
        memset(fields->values + fields->count, 0, sizeof(PnpField));
    } else {
        if (type != PnpFieldText && type != PnpFieldNumber)
            return 0xc0000002;
        if (!n || n > PnpFieldData)
            return 0xc000000d;
        const u8 *data = access_at(a[6], n, R);
        if (!valid_field_data(type, data, n))
            return 0xc000000d;
        if (index == PnpFieldLimit)
            return 0xc000009a;
        PnpField *value = fields->values + index;
        *value = (PnpField){.size = n, .type = type};
        memcpy(value->key, key, PnpFieldKey);
        memcpy(value->data, data, n);
        if (index == fields->count)
            fields->count++;
    }
    if (!interface || driver.phase == PnpOnline) {
        Message m = {.op = interface ? PublishInterfaceFields : PublishNodeFields};
        m.n = pack_pnp_fields(m.data, fields);
        if (!rpc(&m)) {
            if (!interface)
                return 0xc000009a;
            fail("interface property update rejected", m.n);
        }
    }
    *target = next;
    return 0;
}
static u64 pnp_kernel(unsigned id, const u64 *a) {
    if (!pnp_mode)
        fail("PnP DDI outside PnP mode", id);
    switch (id) {
    case ApiIoAttachDeviceToDeviceStack:
        if (a[0] != KDEVICE || a[1] != KPDO || driver.phase != PnpAdding || !driver.installed ||
            driver.attached || load(KPDO + 24, 8) || load(KPDO + 76, 1) != 1)
            return 0;
        save(KPDO + 24, 8, KDEVICE);
        save(KDEVICE + 76, 1, 2);
        save(KDEVICE + 152, 4, load(KPDO + 152, 4));
        driver.attached = 1;
        return KPDO;
    case ApiIoDetachDevice:
        if (a[0] != KPDO || !driver.attached || driver.enabled ||
            (driver.phase != PnpAdding && !(driver.phase == PnpRemoving && driver.completed)))
            fail("invalid IoDetachDevice", a[0]);
        save(KPDO + 24, 8, 0);
        driver.attached = 0;
        return 0;
    case ApiIoGetDevicePropertyData:
        return pnp_typed_property(a, 0);
    case ApiIoSetDevicePropertyData:
        return pnp_set_property(a, 0);
    case ApiIoSetDeviceInterfacePropertyData:
        return pnp_set_property(a, 1);
    case ApiIoGetDeviceInterfacePropertyData:
        return pnp_typed_property(a, 1);
    case ApiIoGetDeviceInterfaces:
        return pnp_list(a);
    case ApiIoGetDeviceProperty:
        return pnp_property(a);
    case ApiIoRegisterDeviceInterface:
        return pnp_register(a);
    case ApiIoSetDeviceInterfaceState:
        return pnp_enable(a);
    case ApiKernelFreeUnicode:
        if (!a[0])
            fail("null RtlFreeUnicodeString", 0);
        if (!load(a[0] + 8, 8))
            return 0;
        if (!driver.allocated || load(a[0] + 8, 8) != KINTERFACE)
            fail("unknown kernel string allocation", a[0]);
        memset(access_at(KINTERFACE, PnpBytes + 2, W), 0, PnpBytes + 2);
        driver.allocated = 0;
        save(a[0], 4, 0);
        save(a[0] + 8, 8, 0);
        return 0;
    case ApiIoForwardIrpSynchronously:
    case ApiIofCallDriver:
        return pnp_forward(id, a);
    default:
        fail("unsupported driver API", id);
    }
}
static void pnp_dispatch(int removing) {
    driver.phase = removing ? PnpRemoving : PnpStarting;
    driver.active = driver.pnp_irp = 1;
    driver.completed = driver.forwarded = driver.creating = driver.buffer = driver.requestor = 0;
    u64 top = KLOCATION + 0x48;
    memset(access_at(KIRP, 0xd0 + 2 * 0x48, W), 0, 0xd0 + 2 * 0x48);
    save(KIRP, 2, 6);
    save(KIRP + 2, 2, 0xd0 + 2 * 0x48);
    save(KIRP + 48, 4, 0xc00000bb);
    save(KIRP + 66, 1, 2);
    save(KIRP + 67, 1, 2);
    save(KIRP + 184, 8, top);
    save(top, 1, IrpPnp);
    save(top + 1, 1, removing ? PnpRemoveDevice : PnpStartDevice);
    save(top + 40, 8, KDEVICE);
    u32 status = call_driver(load(KDRIVER + 112 + 8 * IrpPnp, 8), KDEVICE, KIRP);
    driver.active = driver.pnp_irp = 0;
    if (status || !driver.completed || !driver.forwarded || driver.status || driver.information)
        fail(removing ? "IRP_MN_REMOVE_DEVICE" : "IRP_MN_START_DEVICE", status);
    if (removing) {
        if (driver.enabled || driver.allocated || driver.attached || driver.installed)
            fail("incomplete PnP device removal", KDEVICE);
        driver.phase = PnpRemoved;
    } else {
        if (!driver.enabled || !driver.attached || !driver.installed)
            fail("missing enabled device interface", KDEVICE);
        driver.phase = PnpOnline;
    }
}
static void pnp_start(void) {
    if (load(KDRIVER + 48, 8) != KDRVEXT || !load(KDRVEXT + 8, 8))
        fail("missing DriverExtension.AddDevice", KDRIVER);
    driver.phase = PnpAdding;
    u32 status = call_driver(load(KDRVEXT + 8, 8), KDRIVER, KPDO);
    if (status || !driver.installed || !driver.attached || !driver.registered ||
        load(KDEVICE + 76, 1) != 2 || load(KPDO + 24, 8) != KDEVICE ||
        (load(KDEVICE + 48, 4) & (0x80 | 0x10 | 8 | 4)) != 4)
        fail("AddDevice or buffered function device", status);
    pnp_dispatch(0);
}
