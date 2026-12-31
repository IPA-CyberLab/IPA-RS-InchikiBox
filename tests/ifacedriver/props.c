// Check interface discovery inside the interpreted WDM driver before
// START and before REMOVE. No system or device outside this private bus.
#define DriverEntry pad_init
#include "../pnp/pad.c"
#undef DriverEntry
#include "../ifacekeys/key.h"
API U IoGetDeviceInterfacePropertyData(Unicode *, const InterfaceKey *, U, U, U, B *, U *, U *);
API U IoGetDeviceInterfaces(const B *, Device *, U, W **);
API void ExFreePool(void *);
static const InterfaceKey class_key = INTERFACE_KEY(4), missing = INTERFACE_KEY(2);
static W *old_empty;
static U check_lists(Pad *p) {
    static const B other[16] = {7};
    W *current = 0, *all = 0, *empty = 0;
    U n = p->name.len / 2;
    if (!n || IoGetDeviceInterfaces(other, p->lower, 1, &empty) || !empty || *empty ||
        IoGetDeviceInterfaces(class_id, 0, 1, &all) || !all || all == p->name.text || all[n] ||
        all[n + 1] || IoGetDeviceInterfaces(class_id, p->lower, 0, &current) || !current ||
        current == all || current == empty || all == empty)
        return 0xc1000001;
    for (U i = 0; i < n; ++i)
        if (all[i] != p->name.text[i] || (p->started && current[i] != all[i]))
            return 0xc1000002;
    ExFreePool(empty);
    if (!p->started) {
        if (old_empty || *current)
            return 0xc1000003;
        old_empty = current;
    } else {
        if (current[n] || current[n + 1] || !old_empty || *old_empty || old_empty == current)
            return 0xc1000004;
        ExFreePool(old_empty);
        old_empty = 0;
        ExFreePool(current);
    }
    // The list contains the same opaque name as the descriptor and can
    // be used independently for a property query.
    Unicode name = {p->name.len, (W)(p->name.len + 2), all};
    U needed = 0, type = ~0u;
    B data[17];
    data[0] = data[15] = data[16] = 42;
    if (IoGetDeviceInterfacePropertyData(&name, &enabled, 0, 0, 0, 0, &needed, &type) !=
            0xc0000023 ||
        needed != 1 ||
        IoGetDeviceInterfacePropertyData(&name, &enabled, 0x411, 0, 1, data, &needed, &type) ||
        needed != 1 || type != 17 || data[0] != (p->started ? 255 : 0))
        return 0xc1000005;
    ExFreePool(all);
    data[0] = 42;
    if (IoGetDeviceInterfacePropertyData(&p->name, &class_key, 0, 0, 15, data, &needed, &type) !=
            0xc0000023 ||
        needed != 16 || data[0] != 42 || data[15] != 42 ||
        IoGetDeviceInterfacePropertyData(&p->name, &class_key, 0, 0, 16, data, &needed, &type) ||
        needed != 16 || type != 13 || data[16] != 42)
        return 0xc1000006;
    for (U i = 0; i < 16; ++i)
        if (data[i] != class_id[i])
            return 0xc1000007;
    if (IoGetDeviceInterfacePropertyData(&p->name, &missing, 0, 0, 0, 0, &needed, &type) !=
            0xc0000002 ||
        IoGetDeviceInterfacePropertyData(&p->name, &enabled, 0, 1, 0, 0, &needed, &type) !=
            0xc000000d ||
        IoGetDeviceInterfacePropertyData(&p->name, &enabled, 0x400, 0, 0, 0, &needed, &type) !=
            0xc0000001 ||
        IoGetDeviceInterfaces(class_id, p->lower, 2, &empty) != 0xc000000d)
        return 0xc1000008;
    return 0;
}
static U inspect_lists(Device *d, Irp *r) {
    U result = check_lists(d->pad);
    return result ? finish(r, result, 0) : plug(d, r);
}
U DriverEntry(Driver *driver, Unicode *path) {
    U status = pad_init(driver, path);
    if (!status)
        driver->dispatch[27] = inspect_lists;
    return status;
}
