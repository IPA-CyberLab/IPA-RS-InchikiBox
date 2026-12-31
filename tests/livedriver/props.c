// Use a private property set throughout the lifetime of the virtual pad.
// Only our broker receives these notifications.
#define DriverEntry pad_init
#include "../pnp/pad.c"
#undef DriverEntry
#include "../ifacekeys/key.h"
#include "../ifacelive/custom.h"
API U IoGetDeviceInterfacePropertyData(Unicode *, const InterfaceKey *, U, U, U, void *, U *, U *);
API U IoSetDeviceInterfacePropertyData(Unicode *, const InterfaceKey *, U, U, U, U, const void *);
static U check_number(Unicode *name, U expected) {
    U received = 0, type = 0, n = 0;
    U status = IoGetDeviceInterfacePropertyData(name, &number_key, 0, 0, 4, &received, &n, &type);
    return status || received != expected || n != 4 || type != 7 ? 0xc3000001 : 0;
}
static U init_properties(Driver *driver, Device *pdo) {
    U status = add(driver, pdo);
    if (status)
        return status;
    Unicode *name = &driver->device->pad->name;
    U value = 17;
    if (IoSetDeviceInterfacePropertyData(name, &number_key, 0, 0, 7, 4, &value) ||
        IoSetDeviceInterfacePropertyData(name, &title_key, 0, 0, 18, sizeof title_text, title_text))
        return 0xc3000002;
    value = 19;
    if (IoSetDeviceInterfacePropertyData(name, &number_key, 0, 1, 7, 4, &value) != 0xc00000bb ||
        IoSetDeviceInterfacePropertyData(name, &number_key, 0x400, 0, 7, 4, &value) != 0xc0000001 ||
        IoSetDeviceInterfacePropertyData(name, &number_key, 0, 0, 7, 3, &value) != 0xc000000d ||
        IoSetDeviceInterfacePropertyData(name, &title_key, 0, 0, 18, sizeof title_text - 2,
                                         title_text) != 0xc000000d ||
        IoSetDeviceInterfacePropertyData(name, &enabled, 0, 0, 7, 4, &value) != 0xc0000002)
        return 0xc3000003;
    return check_number(name, 17);
}
static U publish(Device *d, Irp *r) {
    Unicode *name = &d->pad->name;
    if (r->location->args.control_args.output != 4 || !r->buffer)
        return finish(r, 0xc000000d, 0);
    U value = *(U *)r->buffer;
    U status;
    if (value) {
        status = IoSetDeviceInterfacePropertyData(name, &number_key, 0, 0, 7, 4, r->buffer);
        if (!status)
            status = check_number(name, value);
    } else {
        status = IoSetDeviceInterfacePropertyData(name, &number_key, 0, 0, 0, 0, 0);
        U bytes, type;
        if (!status && IoGetDeviceInterfacePropertyData(name, &number_key, 0, 0, 0, 0, &bytes,
                                                        &type) != 0xc0000002)
            status = 0xc3000004;
    }
    return status ? finish(r, status, 0) : transfer(d, r);
}
U DriverEntry(Driver *driver, Unicode *path) {
    U status = pad_init(driver, path);
    if (!status) {
        driver->extension->add = init_properties;
        driver->dispatch[4] = publish;
    }
    return status;
}
