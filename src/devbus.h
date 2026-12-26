#include "status.h"
// One exclusive, buffered virtual device. Channels are selected by the
// broker: user requests come from 0, completions only from 1. There are no
// host device descriptors or guest pointers in this protocol.
enum {
    IrpCreate = 0,
    IrpClose = 2,
    IrpRead = 3,
    IrpWrite = 4,
    IrpControl = 14,
    IrpCleanup = 18,
    UnloadDriver = 255,
    DeviceBase = 0x90000
};
static int device_mode, driver_worker;
static struct {
    Name name;
    unsigned ready, done, busy, sent;
    u32 type, major, access, share, handle, opened;
    u32 input, output, code;
    u64 deadline;
} bus;
static void queue_irp(u32 major, u32 input, u32 output, u32 code) {
    if (bus.busy || input > Chunk || output > Chunk)
        fail("device request state", major);
    bus.major = major;
    bus.busy = 1;
    bus.sent = 0;
    bus.input = input;
    bus.output = output;
    bus.code = code;
    bus.deadline = monotonic() + 4000000000ul;
}
static int device_path(Message *m) {
    return m->op == OpenDisk && !m->value && m->c <= 5 && !pipe_path(m) && m->n >= 8 &&
           decode(m->data, 8) == 0x005c002e005c005cul;
}
static u32 check_open(Message *m) {
    Name name = {0};
    if (!parse_units(&name, m->data + 8, m->n - 8, 1) || !same_name(&name, &bus.name))
        return 2;
    if (m->c != 3 || m->a > 3 || m->b > 7)
        return 87;
    if (bus.handle)
        return 5;
    if (bus.opened == OpenCount)
        return 4;
    return 0;
}
static unsigned check_control(const Message *m) {
    if (m->n > Chunk || m->b > Chunk)
        return 87;
    if ((m->a & 3) || (m->a >> 16) != bus.type)
        return 50;
    if (((m->a >> 14) & 3) & ~bus.access)
        return 5;
    return 0;
}
static int device_user(Channel *c) {
    Message *m = &c->pending;
    if (device_path(m)) {
        u32 error = check_open(m);
        if (!error) {
            bus.access = m->a;
            bus.share = m->b;
            queue_irp(IrpCreate, 0, 0, 0);
            return 1;
        }
        m->value = ~0ul;
        m->error = error;
    } else if (bus.handle && m->value == bus.handle) {
        if (m->op == CloseObject) {
            queue_irp(IrpCleanup, 0, 0, 0);
            return 1;
        }
        if (m->op == ReadDisk || m->op == WriteDisk) {
            int read = m->op == ReadDisk;
            if (!(bus.access & (read ? 1u : 2u)))
                m->error = 5;
            else if (m->n > Chunk)
                m->error = 87;
            else {
                queue_irp(read ? IrpRead : IrpWrite, read ? 0 : m->n, read ? m->n : 0, 0);
                return 1;
            }
        } else if (m->op == DeviceControl) {
            u32 error = check_control(m);
            if (!error) {
                queue_irp(IrpControl, m->n, m->b, m->a);
                return 1;
            }
            m->error = error;
        } else
            return 0;
        m->value = 0;
    } else if (m->op == DeviceControl) {
        m->error = 6;
        m->value = 0;
    } else
        return 0;
    m->n = 0;
    respond(c);
    return 1;
}
static void issue_irp(void) {
    Channel *driver = channels + 1;
    if (!bus.busy || bus.sent || driver->pending.op != NextIrp)
        return;
    Message *m = &driver->pending;
    m->value = bus.major;
    m->a = bus.access;
    m->b = bus.output;
    m->c = bus.major == IrpCreate ? bus.share : bus.code;
    m->n = bus.input;
    if (m->n)
        memcpy(m->data, channels[0].pending.data, m->n);
    bus.sent = 1;
    respond(driver);
}
static int valid_completion(const Message *m) {
    if (!bus.busy || !bus.sent || m->value != bus.major || bus.major == UnloadDriver)
        return 0;
    if (m->a == 0x103 || (m->a && m->b))
        return 0;
    if (bus.major == IrpWrite)
        return !m->n && m->b <= bus.input;
    return m->b == m->n && m->n <= bus.output;
}
static void complete_irp(const Message *m) {
    if (!valid_completion(m))
        fail("invalid IRP completion", m->value);
    Channel *app = channels;
    Message *a = &app->pending;
    u32 status = dos_status(m->a);
    bus.busy = 0;
    bus.deadline = 0;
    if (bus.major == IrpCleanup || bus.major == IrpClose) {
        if (status)
            fail("device cleanup", status);
        if (bus.major == IrpCleanup) {
            queue_irp(IrpClose, 0, 0, 0);
            return;
        }
        bus.access = bus.handle = 0;
        if (!app->pid) {
            queue_irp(UnloadDriver, 0, 0, 0);
            return;
        }
    }
    if (!app->pid || !a->op)
        fail("missing device caller", bus.major);
    a->n = m->b;
    if (m->n)
        memcpy(a->data, m->data, m->n);
    a->value = !status;
    if (bus.major == IrpCreate) {
        if (status)
            a->value = ~0ul;
        else
            a->value = bus.handle = DeviceBase + 4 * ++bus.opened;
    }
    if (status)
        a->error = status;
    respond(app);
}
static void device_driver(Channel *driver) {
    Message *m = &driver->pending;
    if (!bus.ready) {
        if (m->op != DeviceReady || !parse_name(&bus.name, m, 1) || m->a < 0x8000 ||
            m->a > 0xffff || !channels[0].pid || !exact(Write, channels[0].reply[1], "!", 1))
            fail("invalid virtual device", m->a);
        bus.type = m->a;
        bus.ready = 1;
        bus.deadline = 0;
    } else if (m->op == NextIrp && !bus.done && m->n == Chunk) {
        return;
    } else if (m->op == CompleteIrp) {
        complete_irp(m);
    } else if (m->op == DriverDone && !m->n && bus.major == UnloadDriver && bus.busy && bus.sent) {
        bus.done = 1;
        bus.busy = 0;
        bus.deadline = 0;
    } else
        fail("driver protocol", m->op);
    m->n = 0;
    m->value = 1;
    respond(driver);
}
static void device_disconnect(unsigned owner, int code) {
    if (!device_mode)
        return;
    if (owner) {
        if (!bus.done || code)
            fail("abnormal driver exit", code);
        return;
    }
    if (!bus.ready || bus.busy)
        fail("application exit during device I/O", code);
    queue_irp(bus.handle ? IrpCleanup : UnloadDriver, 0, 0, 0);
}
