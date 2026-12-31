// Unified device properties for the private bus. A guest DEVPROPKEY is a
// 16-byte GUID followed by a 32-bit PID, independent of host alignment.
enum {
    KeyStride = 20,
    KeyUInt32 = 7,
    KeyGuid = 13,
    KeyBoolean = 17,
    KeyString = 18,
    KeyStringList = 0x2012,
    KeyInstance = BusPropertyLimit,
    KeyParent,
    KeyInterfaceEnabled,
    KeyInterfaceClass,
    KeyCustom,
    KeyMissing = -1,
    KeyInvalid = -2
};
static const u16 cm_root[] = u"HTREE\\ROOT\\0";
static const ComGuid device_namespace = {{0x4e, 0x25, 0x5c, 0xa4, 0x1c, 0xdf, 0xfd, 0x4e, 0x80,
                                          0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}};
static const ComGuid instance_namespace = {{0xc8, 0x4f, 0xc3, 0x78, 0x4a, 0x10, 0xca, 0x4a, 0x9e,
                                            0xa4, 0x52, 0x4d, 0x52, 0x99, 0x6e, 0x57}};
static const ComGuid display_namespace = {{0x30, 0xf1, 0x25, 0xb7, 0xef, 0x47, 0x1a, 0x10, 0xa5,
                                           0xf1, 0x02, 0x60, 0x8c, 0x9e, 0xeb, 0xac}};
static const ComGuid tree_namespace = {{0xc5, 0xa6, 0x40, 0x43, 0xfa, 0x93, 0x06, 0x47, 0x97, 0x2c,
                                        0x7b, 0x64, 0x80, 0x08, 0xa5, 0xa7}};
typedef struct {
    const ComGuid *format;
    unsigned pid, property;
} BusKey;
// The synthetic root exposes just its own instance ID. No host bus
// properties can be returned by the root or by its one child.
static const BusKey bus_keys[] = {
    {&instance_namespace, 256, KeyInstance},
    {&display_namespace, 10, BusFriendly},
    {&tree_namespace, 8, KeyParent},
    {&device_namespace, 2, BusDescription},
    {&device_namespace, 3, BusHardware},
    {&device_namespace, 4, BusCompatible},
    {&device_namespace, 9, BusClass},
    {&device_namespace, 10, BusClassGuid},
    {&device_namespace, 13, BusManufacturer},
    {&device_namespace, 14, BusFriendly},
    {&device_namespace, 15, BusLocation},
    {&device_namespace, 24, BusEnumerator},
    {&device_namespace, 27, BusDeviceType},
    {&device_namespace, 28, BusExclusive},
    {&device_namespace, 29, BusCharacteristics},
};
// The interface's class GUID belongs to the registered endpoint. It
// differs from the setup class GUID on the device node. This virtual
// driver registers no reference string or interface friendly name.
static const BusKey interface_keys[] = {
    {&interface_namespace, 3, KeyInterfaceEnabled},
    {&interface_namespace, 4, KeyInterfaceClass},
};
typedef struct {
    const BusKey *keys;
    unsigned count;
    int root, enabled;
    const ComGuid *interface_id;
    const PnpFields *fields;
} BusProperties;
static BusProperties node_properties(int root) {
    unsigned n = root ? 1 : sizeof bus_keys / sizeof *bus_keys;
    return (BusProperties){.keys = bus_keys, .count = n, .root = root};
}
static BusProperties interface_properties(const ComGuid *id, int enabled, const PnpFields *fields) {
    return (BusProperties){.keys = interface_keys,
                           .count = sizeof interface_keys / sizeof *interface_keys,
                           .interface_id = id,
                           .enabled = enabled,
                           .fields = fields};
}
static int device_key_list(BusProperties set, u64 dest, unsigned capacity, u64 count) {
    unsigned n = set.count + (set.fields ? set.fields->count : 0);
    if (count)
        save(count, 4, n);
    if (!dest || capacity < n)
        return 0;
    u8 *out = access_at(dest, n * KeyStride, W);
    for (unsigned i = 0; i < set.count; ++i, out += KeyStride) {
        memcpy(out, set.keys[i].format->data, 16);
        encode(out + 16, 4, set.keys[i].pid);
    }
    if (set.fields)
        for (unsigned i = 0; i < set.fields->count; i++, out += KeyStride)
            memcpy(out, set.fields->values[i].key, KeyStride);
    return 1;
}
static int device_key(u64 key, BusProperties set) {
    const u8 *in = access_at(key, KeyStride, R);
    ComGuid format;
    memcpy(format.data, in, 16);
    unsigned pid = decode(in + 16, 4);
    if (pid < 2)
        return KeyInvalid;
    for (unsigned i = 0; i < set.count; ++i) {
        const BusKey *k = set.keys + i;
        if (k->pid == pid && interface_equal(&format, k->format))
            return k->property;
    }
    if (set.fields) {
        unsigned index = find_pnp_field(set.fields, in);
        if (index < set.fields->count)
            return KeyCustom + index;
    }
    return KeyMissing;
}
static void typed_device_value(unsigned prop, BusProperties set, DeviceValue *v) {
    if (prop >= KeyCustom && set.fields && prop - KeyCustom < set.fields->count) {
        const PnpField *field = &set.fields->values[prop - KeyCustom];
        _Static_assert(sizeof field->data <= sizeof v->data && KeyStride == (int)PnpFieldKey,
                       "property capacity");
        v->type = field->type;
        v->size = field->size;
        memcpy(v->data, field->data, field->size);
    } else if (prop == KeyInterfaceClass) {
        v->type = KeyGuid;
        v->size = 16;
        memcpy(v->data, set.interface_id->data, 16);
    } else if (prop == KeyInterfaceEnabled) {
        v->type = KeyBoolean;
        v->size = 1;
        v->data[0] = set.enabled ? 0xff : 0;
    } else if (prop == KeyInstance || prop == KeyParent) {
        int parent = set.root || prop == KeyParent;
        const u16 *text = parent ? cm_root : pnp_instance;
        v->type = KeyString;
        v->size = parent ? sizeof cm_root : sizeof pnp_instance;
        for (unsigned i = 0; i < v->size; i += 2)
            encode(v->data + i, 2, text[i / 2]);
    } else if (prop == BusClassGuid) {
        v->type = KeyGuid;
        v->size = 16;
        memcpy(v->data, setup_class.data, 16);
    } else if (prop == BusExclusive) {
        v->type = KeyBoolean;
        v->size = 1;
        v->data[0] = BusPdoExclusive ? 0xff : 0;
    } else {
        if (!device_value(prop, 1, v))
            fail("unmapped device property", prop);
        v->type = v->type == 7 ? KeyStringList : v->type == 4 ? KeyUInt32 : KeyString;
    }
}
