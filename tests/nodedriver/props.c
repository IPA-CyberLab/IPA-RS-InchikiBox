// A virtual pad with the same custom key on its device node and interface.
#define DriverEntry pad_init
#include "../pnp/pad.c"
#undef DriverEntry
#include "../ifacekeys/key.h"
#include "../ifacelive/custom.h"
API U IoGetDevicePropertyData(Device *, const InterfaceKey *, U, U, U, void *, U *, U *);
API U IoSetDevicePropertyData(Device *, const InterfaceKey *, U, U, U, U, const void *);
API U IoSetDeviceInterfacePropertyData(Unicode *, const InterfaceKey *, U, U, U, U, const void *);
static Device *node;
static U read_number(U *value) {
    U bytes = 0, type = 0, result = 0;
    U rc = IoGetDevicePropertyData(node, &number_key, 0, 0, 0, 0, &bytes, &type);
    if (rc == 0xc0000034) {
        *value = 0;
        return 0;
    }
    if (rc != 0xc0000023 || bytes != 4)
        return 0xc4000001;
    rc = IoGetDevicePropertyData(node, &number_key, 0, 0, bytes, &result, &bytes, &type);
    if (rc || type != 7 || bytes != 4 || !result)
        return 0xc4000002;
    *value = result;
    return 0;
}
static U initialize(Driver *d, Device *pdo) {
    node = pdo;
    U status = add(d, pdo);
    if (status)
        return status;
    U prior, unchanged, sample = 17;
    if (read_number(&prior))
        return 0xc4000003;
    if (IoSetDevicePropertyData(d->device, &number_key, 0, 0, 7, 4, &sample) != 0xc000000d ||
        IoSetDevicePropertyData(node, &number_key, 0, 2, 7, 4, &sample) != 0xc00000bb ||
        IoSetDevicePropertyData(node, &number_key, 0, 0, 7, 3, &sample) != 0xc000000d ||
        IoSetDevicePropertyData(node, &enabled, 0, 0, 7, 4, &sample) != 0xc0000002 ||
        read_number(&unchanged) || prior != unchanged)
        return 0xc4000004;
    return IoSetDeviceInterfacePropertyData(&d->device->pad->name, &number_key, 0, 0, 7, 4,
                                            &sample);
}
static U update(Device *d, Irp *r) {
    if (r->location->args.control_args.output != 4 || !r->buffer)
        return finish(r, 0xc000000d, 0);
    U value = *(U *)r->buffer, result, status;
    if (value) {
        // Both 0 (number) and PLUGPLAY_PROPERTY_PERSISTENT (title) must persist.
        status = IoSetDevicePropertyData(node, &number_key, 0, 0, 7, 4, &value);
        if (!status)
            status =
                IoSetDevicePropertyData(node, &title_key, 0, 1, 18, sizeof title_text, title_text);
    } else {
        status = IoSetDevicePropertyData(node, &number_key, 0, 1, 0, 0, 0);
        if (!status)
            status = IoSetDevicePropertyData(node, &title_key, 0, 0, 0, 0, 0);
    }
    if (!status && (read_number(&result) || result != value))
        status = 0xc4000005;
    return status ? finish(r, status, 0) : transfer(d, r);
}
U DriverEntry(Driver *d, Unicode *p) {
    U rc = pad_init(d, p);
    if (!rc) {
        d->extension->add = initialize;
        d->dispatch[4] = update;
    }
    return rc;
}
