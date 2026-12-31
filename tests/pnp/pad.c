// No physical device, bus or operating-system installation. These layouts
// cover only the 64-bit public fields used by this in-session test driver.
#include "public.h"
typedef struct {
    W len, cap;
    W *text;
} Unicode;
typedef struct Device Device;
typedef struct Driver Driver;
typedef struct {
    B major, minor, flags, control, reserved[4];
    union {
        H resources[2];
        struct {
            U output, pad, input, pad2, code;
        } control_args;
        B bytes[32];
    } args;
    Device *target;
    H file, completion, context;
} Location;
typedef struct {
    W type, size;
    B opaque[20];
    B *buffer;
    B reserved[16];
    U status;
    Q info;
    B mode, pending, depth, current;
    B private_fields[116];
    Location *location;
} Irp;
typedef struct {
    Device *lower;
    Unicode name;
    U started, open, count, length;
    B bytes[64];
} Pad;
struct Device {
    W type, size;
    U reserved;
    Driver *driver;
    Device *next, *attached;
    B opaque[16];
    U flags, properties;
    H volume;
    Pad *pad;
    U kind;
    B depth;
};
typedef struct {
    H reserved;
    U (*add)(Driver *, Device *);
} Extension;
struct Driver {
    B prefix[8];
    Device *device;
    B opaque[32];
    Extension *extension;
    B opaque2[48];
    void (*unload)(Driver *);
    U (*dispatch[28])(Device *, Irp *);
};
_Static_assert(__builtin_offsetof(Irp, location) == 184, "IRP stack");
_Static_assert(__builtin_offsetof(Irp, current) == 67, "IRP index");
_Static_assert(sizeof(Location) == 72, "IO_STACK_LOCATION");
_Static_assert(__builtin_offsetof(Driver, extension) == 48, "DRIVER_OBJECT extension");
_Static_assert(__builtin_offsetof(Driver, dispatch) == 112, "DRIVER_OBJECT dispatch");
_Static_assert(__builtin_offsetof(Device, depth) == 76, "DEVICE_OBJECT StackSize");
API U IoCreateDevice(Driver *, U, Unicode *, U, U, B, Device **);
API void IoDeleteDevice(Device *);
API Device *IoAttachDeviceToDeviceStack(Device *, Device *);
API void IoDetachDevice(Device *);
API U IoRegisterDeviceInterface(Device *, const B *, Unicode *, Unicode *);
API U IoSetDeviceInterfaceState(Unicode *, B);
API B IoForwardIrpSynchronously(Device *, Irp *);
API U IofCallDriver(Device *, Irp *);
API void IofCompleteRequest(Irp *, signed char);
API void RtlFreeUnicodeString(Unicode *);
static U finish(Irp *r, U status, U n) {
    r->status = status;
    r->info = n;
    IofCompleteRequest(r, 0);
    return status;
}
static U plug(Device *d, Irp *r) {
    Pad *p = d->pad;
    Location *s = r->location;
    if (r->mode || r->depth != 2 || r->current != 2 || s->target != d || s->file ||
        s->major != 27 || !p->lower || p->lower->attached != d || p->open)
        return finish(r, 0xc000000d, 0);
    if (!s->minor && !p->started && !s->args.resources[0] && !s->args.resources[1]) {
        if (!IoForwardIrpSynchronously(p->lower, r) || r->status || r->location != s ||
            r->current != 2 || s->target != d)
            return finish(r, 0xc0000001, 0);
        U status = IoSetDeviceInterfaceState(&p->name, 1);
        if (!status) {
            p->started = 1;
            if (IoSetDeviceInterfaceState(&p->name, 1) != 0x40000000)
                return finish(r, 0xc0000001, 0);
        }
        return finish(r, status, 0);
    }
    if (s->minor == 2 && p->started) {
        if (IoSetDeviceInterfaceState(&p->name, 0))
            return finish(r, 0xc0000001, 0);
        p->started = 0;
        r->status = 0;
        // IoSkipCurrentIrpStackLocation on both 64-bit ABIs.
        r->current++;
        r->location++;
        U status = IofCallDriver(p->lower, r);
        IoDetachDevice(p->lower);
        RtlFreeUnicodeString(&p->name);
        if (p->name.text || p->name.len || p->name.cap)
            return 0xc0000001;
        IoDeleteDevice(d);
        return status;
    }
    return finish(r, 0xc0000010, 0);
}
static U transfer(Device *d, Irp *r) {
    Pad *p = d->pad;
    Location *s = r->location;
    if (!p->started || s->target != d || !s->file || r->mode != 1 || r->depth != 2 ||
        r->current != 2)
        return finish(r, 0xc000000d, 0);
    U n = s->args.control_args.output;
    if (s->major == 0 && !p->open) {
        p->open = 1;
        p->count++;
    } else if (s->major == 18 && p->open == 1)
        p->open = 2;
    else if (s->major == 2 && p->open == 2)
        p->open = 0;
    else if (p->open == 1 && s->major == 4 && n <= sizeof p->bytes) {
        for (U i = 0; i < n; ++i)
            p->bytes[i] = r->buffer[i];
        p->length = n;
        return finish(r, 0, n);
    } else if (p->open == 1 && s->major == 3) {
        if (n > p->length)
            n = p->length;
        for (U i = 0; i < n; ++i)
            r->buffer[i] = p->bytes[i];
        return finish(r, 0, n);
    } else if (p->open == 1 && s->major == 14 && s->args.control_args.code == (U)Inspect) {
        if (n < 8)
            return finish(r, 0xc0000023, 0);
        ((U *)r->buffer)[0] = p->count;
        ((U *)r->buffer)[1] = p->length;
        return finish(r, 0, 8);
    } else
        return finish(r, 0xc0000010, 0);
    return finish(r, 0, 0);
}
static U add(Driver *driver, Device *pdo) {
    Device *d;
    if (!pdo || pdo->depth != 1 || pdo->attached || driver->device)
        return 0xc000000d;
    U status = IoCreateDevice(driver, sizeof(Pad), 0, Type, 0x100, 0, &d);
    if (status)
        return status;
    Pad *p = d->pad;
    p->lower = IoAttachDeviceToDeviceStack(d, pdo);
    if (!p->lower) {
        IoDeleteDevice(d);
        return 0xc0000001;
    }
    status = IoRegisterDeviceInterface(pdo, class_id, 0, &p->name);
    if (status) {
        IoDetachDevice(p->lower);
        IoDeleteDevice(d);
        return status;
    }
    if (!p->name.len || p->name.cap <= p->name.len || !p->name.text || d->depth != 2 ||
        pdo->attached != d || driver->device != d || !(d->flags & 128))
        return 0xc0000001;
    d->flags = (d->flags | 4u) & ~128u;
    return 0;
}
static void unload(Driver *driver) {
    if (driver->device)
        IoDeleteDevice(driver->device);
}
U DriverEntry(Driver *driver, Unicode *path) {
    if (!driver->extension || !path || !path->len)
        return 0xc000000d;
    driver->extension->add = add;
    driver->unload = unload;
    driver->dispatch[27] = plug;
    driver->dispatch[0] = driver->dispatch[2] = driver->dispatch[3] = driver->dispatch[4] =
        driver->dispatch[14] = driver->dispatch[18] = transfer;
    return 0;
}
