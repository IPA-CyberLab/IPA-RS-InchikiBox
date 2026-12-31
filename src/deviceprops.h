#pragma once
#include "pnpname.h"
#include "sjis.h"
// One private setup class for the virtual bus. It is independent of the
// interface class chosen at run time by the attached function driver.
static const ComGuid setup_class = {{0x75, 0x6f, 0x7a, 0x40, 0xe0, 0x92, 0x75, 0x4c, 0xb1, 0xcd,
                                     0xbe, 0x56, 0x29, 0x41, 0x26, 0xd7}};
// The virtual root bus defines its own device properties. The three ABI
// families use different property numbers and share values, never pointers.
enum {
    BusDescription = 0,
    BusHardware = 1,
    BusCompatible = 2,
    BusClass = 7,
    BusClassGuid = 8,
    BusManufacturer = 11,
    BusFriendly = 12,
    BusLocation = 13,
    BusEnumerator = 22,
    BusDeviceType = 25,
    BusExclusive = 26,
    BusCharacteristics = 27,
    BusPropertyLimit = 37,
    BusPdoType = 0x22,
    BusPdoFlags = 0x100,
    BusPdoExclusive = 1
};
typedef struct {
    unsigned type, size;
    u8 data[128];
} DeviceValue;
typedef struct {
    const u16 *text;
    unsigned units;
} DeviceString;
#define BUS_STRING(s)                                                                              \
    { s, sizeof(s) / 2 }
static const DeviceString device_strings[] = {
    [BusDescription] = BUS_STRING(u"InchikiBox 仮想メモリ装置"),
    [BusHardware] = BUS_STRING(u"ROOT\\INCHIKI\0"),
    [BusCompatible] = BUS_STRING(u"INCHIKI\\Memory\0INCHIKI\\Virtual\0"),
    [BusClass] = BUS_STRING(u"InchikiBox"),
    [BusManufacturer] = BUS_STRING(u"InchikiBox"),
    [BusFriendly] = BUS_STRING(u"仮想メモリ装置 0"),
    [BusLocation] = BUS_STRING(u"仮想バス 0"),
    [BusEnumerator] = BUS_STRING(u"ROOT"),
};
#undef BUS_STRING
static int device_value(unsigned prop, int wide, DeviceValue *value) {
    if (prop >= BusDeviceType && prop <= BusCharacteristics) {
        value->type = 4; // REG_DWORD
        value->size = 4;
        unsigned number = prop == BusDeviceType  ? BusPdoType
                          : prop == BusExclusive ? BusPdoExclusive
                                                 : BusPdoFlags;
        encode(value->data, 4, number);
        return 1;
    }
    u16 text[ComGuidChars + 1];
    DeviceString source;
    if (prop == BusClassGuid) {
        com_print_id(&setup_class, text);
        source = (DeviceString){text, ComGuidChars + 1};
    } else {
        if (prop >= sizeof device_strings / sizeof *device_strings || !device_strings[prop].text)
            return 0;
        source = device_strings[prop];
    }
    value->type = prop == BusHardware || prop == BusCompatible ? 7 : 1; // MULTI_SZ or SZ
    if (source.units > sizeof value->data / 2)
        fail("virtual device property exceeds storage", prop);
    value->size = 0;
    for (unsigned i = 0; i < source.units; ++i) {
        unsigned c = source.text[i];
        u8 *dest = value->data + value->size;
        if (wide) {
            encode(dest, 2, c);
            value->size += 2;
        } else {
            unsigned bytes = encode_sjis(c, dest);
            if (!bytes)
                fail("unencodable virtual device property", prop);
            value->size += bytes;
        }
    }
    return 1;
}
static int copy_device_value(const DeviceValue *v, u64 type, u64 dest, unsigned room, u64 bytes) {
    if (bytes)
        save(bytes, 4, v->size);
    if (type)
        save(type, 4, v->type);
    if (!dest || room < v->size)
        return 0;
    memcpy(access_at(dest, v->size, W), v->data, v->size);
    return 1;
}
