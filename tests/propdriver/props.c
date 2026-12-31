// An alternate build of our private virtual function driver. It reads
// properties of its PDO before attaching, with no guest registry handle.
#define DriverEntry pad_init
#include "../pnp/pad.c"
#undef DriverEntry
#include "../devprops/values.h"
API U IoGetDeviceProperty(Device *, U, U, void *, U *);
static U inspect_add(Driver *driver, Device *pdo) {
    B out[128];
    U size = 0;
    if (IoGetDeviceProperty(pdo, ~0u, sizeof out, out, &size) != 0xc00000f0)
        return 0xc0000001;
    for (U i = 0; i < sizeof values / sizeof *values; ++i) {
        const Expected *e = &values[i];
        if (IoGetDeviceProperty(pdo, e->io, 0, 0, &size) != 0xc0000023 || size != e->nw || !size ||
            size >= sizeof out)
            return 0xc000000d;
        out[0] = out[size - 1] = out[size] = 0x55;
        if (IoGetDeviceProperty(pdo, e->io, size - 1, out, &size) != 0xc0000023 || size != e->nw ||
            out[0] != 0x55 || out[size - 1] != 0x55)
            return 0xc0000023;
        if (IoGetDeviceProperty(pdo, e->io, size, out, &size) || size != e->nw ||
            !equal(out, e->w, size) || out[size] != 0x55)
            return 0xc000003e;
    }
    return add(driver, pdo);
}
U DriverEntry(Driver *driver, Unicode *path) {
    U status = pad_init(driver, path);
    if (!status)
        driver->extension->add = inspect_add;
    return status;
}
