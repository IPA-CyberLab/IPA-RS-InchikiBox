// For the user-space I/O model only. No hardware, bus or host I/O.
// The layout of each field used here is derived from the 64-bit public
// DDI structure descriptions. Opaque spans do not model omitted fields.
#include "protocol.h"
typedef struct {
    W length, capacity;
    W *text;
} Unicode;
typedef struct {
    B major;
    B reserved[7];
    U length, pad1, input, pad2, code;
    B rest[12];
    H device, file;
} Location;
typedef struct {
    B prefix[24];
    B *buffer;
    B reserved[16];
    U status;
    Q info;
    B mode;
    B rest[119];
    Location *location;
} Request;
typedef struct {
    U length, opens, phase;
    union {
        U first;
        B page[64];
    };
} Journal;
typedef struct {
    B opaque[48];
    U flags;
    B reserved[12];
    Journal *state;
    U type;
} Device;
typedef struct Driver Driver;
struct Driver {
    B prefix[8];
    Device *device;
    B fields[88];
    void (*unload)(Driver *);
    U (*dispatch[28])(Device *, Request *);
};
_Static_assert(__builtin_offsetof(Request, location) == 184, "IRP");
_Static_assert(__builtin_offsetof(Location, file) == 48, "IO stack");
_Static_assert(__builtin_offsetof(Driver, dispatch) == 112, "DRIVER_OBJECT");
_Static_assert(__builtin_offsetof(Device, state) == 64, "DEVICE_OBJECT");
API void RtlInitUnicodeString(Unicode *, const W *);
API U IoCreateDevice(Driver *, U, Unicode *, U, U, B, Device **);
API void IoDeleteDevice(Device *);
API U IoCreateSymbolicLink(Unicode *, Unicode *);
API U IoDeleteSymbolicLink(Unicode *);
API void IofCompleteRequest(Request *, signed char);
static Unicode link;
static U handle(Device *d, Request *r) {
    Location *s = r->location;
    Journal *j = d->state;
    U status = 0xc0000010, done = 0, n = s->length;
    if (r->mode != 1 || s->device != d || !s->file)
        status = 0xc000000d;
    else if (s->major == 0) {
        if (!j->phase) {
            j->phase = 1;
            j->opens++;
            status = 0;
        }
    } else if (s->major == 18 && j->phase == 1) {
        j->phase = 2;
        status = 0;
    } else if (s->major == 2 && j->phase == 2) {
        j->phase = 0;
        status = 0;
    } else if (j->phase == 1) {
        if (s->major == 4) {
            if (n > sizeof j->page)
                status = 0xc000000d;
            else {
                for (U i = 0; i < n; i++)
                    j->page[i] = r->buffer[i];
                done = j->length = n;
                status = 0;
            }
        } else if (s->major == 3) {
            done = n < j->length ? n : j->length;
            for (U i = 0; i < done; i++)
                r->buffer[i] = j->page[i];
            status = 0;
        } else if (s->major == 14 && s->code == Inspect) {
            status = 0xc0000023;
            if (n >= 8) {
                ((U *)r->buffer)[0] = j->opens;
                ((U *)r->buffer)[1] = j->length;
                done = 8;
                status = 0;
            }
        } else if (s->major == 14 && s->code == Exchange) {
            status = 0xc000000d;
            if (s->input == 4 && n >= 4 && j->length >= 4) {
                U old = j->first;
                j->first = *(U *)r->buffer;
                *(U *)r->buffer = old;
                done = 4;
                status = 0;
            }
        }
    }
    r->status = status;
    r->info = done;
    IofCompleteRequest(r, 0);
    return status;
}
static void unload(Driver *driver) {
    if (driver->device->state->phase == 0 && !IoDeleteSymbolicLink(&link))
        IoDeleteDevice(driver->device);
}
U DriverEntry(Driver *driver, Unicode *path) {
    if (!path || !path->length)
        return 0xc000000d;
    Unicode name;
    RtlInitUnicodeString(&name, L"\\Device\\IBJournal");
    RtlInitUnicodeString(&link, L"\\DosDevices\\IBJournal");
    Device *device;
    U status = IoCreateDevice(driver, sizeof(Journal), &name, Type, 0x100, 1, &device);
    if (status)
        return status;
    status = IoCreateSymbolicLink(&link, &name);
    if (status) {
        IoDeleteDevice(device);
        return status;
    }
    driver->unload = unload;
    driver->dispatch[0] = driver->dispatch[2] = driver->dispatch[3] = driver->dispatch[4] =
        driver->dispatch[14] = driver->dispatch[18] = handle;
    device->flags = (device->flags | 4u) & ~128u;
    return 0;
}
