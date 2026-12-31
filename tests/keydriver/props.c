// Standalone test driver. Run these checks in AddDevice on the interpreted
// PDO, before attaching the existing function driver to the virtual stack.
#define DriverEntry pad_init
#include "../pnp/pad.c"
#undef DriverEntry
#include "../devkeys/values.h"
API U IoGetDevicePropertyData(Device *, const Property *, U, U, U, B *, U *, U *);
static U read_keys(Driver *driver, Device *pdo) {
    B bytes[132];
    U length = 0, type = ~0u;
    if (IoGetDevicePropertyData(pdo, &absent, 0, 0, 0, 0, &length, &type) != 0xc0000034 ||
        IoGetDevicePropertyData(pdo, &invalid, 0, 0, 0, 0, &length, &type) != 0xc000000d ||
        IoGetDevicePropertyData(pdo, &bus[0].key, 0, 1, 0, 0, &length, &type) != 0xc000000d ||
        IoGetDevicePropertyData(pdo, &bus[0].key, 0x409, 0, 0, 0, &length, &type) != 0xc00000bb)
        return 0xc0000001;
    for (U i = 0; i < Keys; ++i) {
        const Record *r = &bus[i];
        U n = r->size;
        if (!n || n >= sizeof bytes ||
            IoGetDevicePropertyData(pdo, &r->key, 0, 0, 0, 0, &length, &type) != 0xc0000023 ||
            length != n)
            return 0xc000000d;
        bytes[0] = bytes[n - 1] = bytes[n] = 0x55;
        if (IoGetDevicePropertyData(pdo, &r->key, 0, 0, n - 1, bytes, &length, &type) !=
                0xc0000023 ||
            length != n || bytes[0] != 0x55 || bytes[n - 1] != 0x55)
            return 0xc0000023;
        if (IoGetDevicePropertyData(pdo, &r->key, 0x411, 0, n, bytes, &length, &type) ||
            length != n || type != r->type || !match(bytes, r->data, n) || bytes[n] != 0x55)
            return 0xc000003e;
    }
    return add(driver, pdo);
}
U DriverEntry(Driver *driver, Unicode *path) {
    U status = pad_init(driver, path);
    if (!status)
        driver->extension->add = read_keys;
    return status;
}
