// Freestanding WDM fixture for --device. No host device and no Windows load.
#include "shared.h"
typedef struct {
    W bytes, max;
    const W *text;
} Unicode;
typedef struct {
    H qos, state;
    U access, options;
} Security;
typedef struct {
    ReportData report;
    U length, phase;
    B bytes[Bytes];
} Store;
typedef struct Device {
    B prefix[48];
    U flags, attributes;
    H vpb;
    Store *store;
} Device;
typedef struct {
    W type, size;
    Device *device;
    H vpb;
    Store *context;
    B rest[40];
    B locked, pending, read, write, del, share_read, share_write, share_del;
    U flags;
    Unicode name;
    Q position;
} File;
typedef struct {
    B major;
    B flags[7];
    union {
        struct {
            Security *security;
            U options, pad;
            W attributes, share;
        } create;
        struct {
            U size, pad, key, flags;
            Q offset;
        } transfer;
        struct {
            U out, pad1, in, pad2, code;
        } control;
    };
    B tail[8];
    Device *device;
    File *file;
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
typedef struct Driver Driver;
struct Driver {
    B prefix[8];
    Device *device;
    B fields[88];
    void (*unload)(Driver *);
    U (*dispatch[28])(Device *, Request *);
};
_Static_assert(__builtin_offsetof(Request, location) == 184 &&
                   __builtin_offsetof(Request, info) == 56,
               "IRP");
_Static_assert(__builtin_offsetof(Location, transfer.offset) == 24 &&
                   __builtin_offsetof(Location, file) == 48,
               "IO_STACK_LOCATION");
_Static_assert(__builtin_offsetof(File, read) == 74 && __builtin_offsetof(File, position) == 104,
               "FILE_OBJECT");
_Static_assert(__builtin_offsetof(Driver, dispatch) == 112 &&
                   __builtin_offsetof(Device, store) == 64,
               "device");
API void RtlInitUnicodeString(Unicode *, const W *);
API U IoCreateDevice(Driver *, U, Unicode *, U, U, B, Device **);
API void IoDeleteDevice(Device *);
API U IoCreateSymbolicLink(Unicode *, Unicode *);
API U IoDeleteSymbolicLink(Unicode *);
API void IofCompleteRequest(Request *, signed char);
API U IoGetRequestorProcessId(Request *);
static Unicode link;
static U request(Device *d, Request *r) {
    Location *s = r->location;
    File *f = s->file;
    Store *state = d->store;
    ReportData *info = &state->report;
    U status = 0xc000000d, done = 0;
    if (r->mode != 1 || !f || f->device != d || s->device != d)
        goto finish;
    if (!s->major) {
        if (state->phase || f->context || !s->create.security || f->position || !(f->flags & 2))
            goto finish;
        info->access = s->create.security->access;
        info->share = s->create.share;
        info->options = s->create.options;
        if ((info->access & 3) != (U)(f->read | (f->write << 1)) ||
            info->share != (U)(f->share_read | (f->share_write << 1) | (f->share_del << 2)))
            goto finish;
        state->phase = 1;
        f->context = state;
        info->opens++;
        status = 0;
    } else if (f->context == state && state->phase == 1) {
        if (s->major == 18) {
            state->phase = 2;
            info->cleanups++;
            status = 0;
        } else if (s->major == 9) {
            if (f->write) {
                info->flushes++;
                status = 0;
            }
        } else if (s->major == 3 || s->major == 4) {
            Q offset = s->transfer.offset;
            U n = s->transfer.size;
            if (offset > Bytes)
                goto finish;
            if (s->major == 4 && f->write) {
                if (n > Bytes - offset) {
                    status = 0xc000007f;
                    goto finish;
                }
                for (U i = 0; i < n; i++)
                    state->bytes[offset + i] = r->buffer[i];
                if (n && offset + n > state->length)
                    state->length = offset + n;
                done = n;
                status = 0;
            } else if (s->major == 3 && f->read) {
                if (n && offset >= state->length) {
                    status = 0xc0000011;
                    goto finish;
                }
                while (done < n && offset + done < state->length) {
                    r->buffer[done] = state->bytes[offset + done];
                    done++;
                }
                status = 0;
            }
        } else if (s->major == 14) {
            if (s->control.code == (U)Report) {
                status = 0xc0000023;
                if (s->control.out >= sizeof *info) {
                    info->position = f->position;
                    info->pid = IoGetRequestorProcessId(r);
                    for (U i = 0; i < sizeof *info; i++)
                        r->buffer[i] = ((B *)info)[i];
                    done = sizeof *info;
                    status = 0;
                }
            } else if (s->control.code == (U)Echo && s->control.in == s->control.out) {
                done = s->control.in;
                for (U i = 0; i < done; i++)
                    r->buffer[i] ^= (B)(3 * i + 1);
                status = 0;
            } else if (s->control.code == (U)Reject)
                status = 0xe05700ab;
            else
                status = 0xc0000010;
        }
    } else if (f->context == state && state->phase == 2 && s->major == 2) {
        state->phase = 0;
        f->context = 0;
        info->closes++;
        status = 0;
    }
finish:
    r->status = status;
    r->info = done;
    IofCompleteRequest(r, 0);
    return status;
}
static void unload(Driver *d) {
    Store *s = d->device->store;
    if (!s->phase && s->report.opens == s->report.cleanups && s->report.opens == s->report.closes &&
        !IoDeleteSymbolicLink(&link))
        IoDeleteDevice(d->device);
}
U DriverEntry(Driver *d, Unicode *path) {
    if (!path || !path->bytes)
        return 0xc000000d;
    Unicode name;
    RtlInitUnicodeString(&name, L"\\Device\\IBPage");
    RtlInitUnicodeString(&link, L"\\DosDevices\\IBPage");
    Device *dev;
    U result = IoCreateDevice(d, sizeof(Store), &name, Type, 0x100, 1, &dev);
    if (result)
        return result;
    result = IoCreateSymbolicLink(&link, &name);
    if (result) {
        IoDeleteDevice(dev);
        return result;
    }
    d->unload = unload;
    d->dispatch[0] = d->dispatch[2] = d->dispatch[3] = d->dispatch[4] = d->dispatch[9] =
        d->dispatch[14] = d->dispatch[18] = request;
    dev->flags = (dev->flags | 4) & ~128u;
    return 0;
}
