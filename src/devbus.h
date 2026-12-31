#include "status.h"
#include "pnpname.h"
#include "pnpfields.h"
_Static_assert(PnpFieldQuery <= (int)FileBytes, "virtual interface payload");
// One exclusive, buffered virtual device. Channels are selected by the
// broker: user requests come from 0, completions only from 1. There are no
// host device descriptors or guest pointers in this protocol.
enum {
    IrpCreate = 0,
    IrpClose = 2,
    IrpRead = 3,
    IrpWrite = 4,
    IrpFlush = 9,
    IrpControl = 14,
    IrpCleanup = 18,
    IrpPnp = 27,
    UnloadDriver = 255,
    IrpHeader = 16,
    DeviceBase = 0x90000
};
static int driver_worker;
static struct {
    Name name, device;
    ComGuid interface_class;
    PnpFields fields;
    unsigned ready, done, busy, sent;
    u32 type, major, access, share, options, refs, opened;
    u8 flags[OpenCount];
    u64 position, offset;
    u32 input, output, code;
    u64 deadline;
    SyncObject *event;
} bus;
#include "devhandles.h"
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
// Only the controller pipe can reach this function, after the SCM has
// checked the service handle, access mask and current state. No path,
// command line or address is passed from the controller to the SYS worker.
static unsigned driver_control(Message *m, int *defer) {
    if (m->op == ScStart) {
        if (bus.ready || bus.busy || bus.refs || !channels[1].pid)
            return 1061;
        scm.status[1] = ServiceStarting;
        scm.status[3] = 0;
        scm.status[6] = 4000;
        scm.released = 1;
        bus.deadline = monotonic() + 4000000000ul;
        if (!exact(Write, channels[1].reply[1], "!", 1))
            fail("driver service handshake", 0);
    } else if (m->a == 4) {
        sc_status(m, sc_control_bytes(m));
        m->value = 1;
        return 0;
    } else {
        // Synchronous sessions cannot drain an open reference while the
        // same controller waits for STOP. Leave the running service intact.
        if (bus.refs || bus.busy)
            return 170;
        scm.status[1] = ServiceStopping;
        scm.status[2] = 0;
        scm.status[6] = 4000;
        queue_irp(UnloadDriver, 0, 0, 0);
    }
    *defer = 1;
    return 0;
}
static void driver_stopped(unsigned error) {
    unsigned opened = bus.opened;
    memset(&bus, 0, sizeof bus);
    bus.opened = opened; // Keep retired handle numbers dead across starts.
    scm.released = scm.connected = scm.registered = 0;
    scm.status[1] = ServiceStopped;
    scm.status[2] = scm.status[6] = 0;
    scm.status[3] = error;
    sc_retire();
    sc_complete(error);
}
static int device_path(Message *m) {
    return m->op == OpenDisk && !m->value && m->c <= 5 && !pipe_path(m) && m->n >= 8 &&
           (decode(m->data, 8) == 0x005c002e005c005cul || pnp_path(m->data, m->n));
}
static u32 check_open(Message *m) {
    Name name = {0};
    if (!bus.ready || bus.done)
        return 2;
    int native = m->op == NativeDeviceOpen;
    unsigned skip = native ? 0 : 8;
    if (native && (m->value > 1 || (m->c != 32 && m->c != 96)))
        return 87;
    if (pnp_mode) {
        u16 path[PnpUnits + 1];
        pnp_name(&bus.interface_class, 0, path);
        if (m->n != PnpBytes - 8 + skip || (native && m->value) ||
            !pnp_equal(m->data, path + 4 - skip / 2, m->n / 2))
            return 2;
    } else {
        const Name *expected = native && m->value ? &bus.device : &bus.name;
        if (m->n < skip || !parse_units(&name, m->data + skip, m->n - skip, 1) ||
            !same_name(&name, expected))
            return 2;
    }
    if ((!native && m->c != 3) || (m->a & ~0x12019fu) || m->b > 7 || m->inherit > 1)
        return 87;
    if (bus.refs)
        return 5;
    if (device_slot() == OpenCount)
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
// The same queue carries Win32 and native requests. NativeDevice has a
// separate completion envelope because a driver's private NTSTATUS need
// not have a Win32 equivalent. Only the broker chooses the IRP major.
static unsigned device_transfer(unsigned major, unsigned n, u64 offset) {
    int read = major == IrpRead;
    if (!(bus.access & (read ? 1u : 2u)))
        return 5;
    if (offset == ~1ul)
        offset = bus.position;
    if (offset == ~0ul)
        return 50; // A byte stream has no general append operation.
    if (n > Chunk || offset > 0x7ffffffffffffffful - n)
        return 87;
    bus.offset = offset;
    queue_irp(major, read ? 0 : n, read ? n : 0, 0);
    return 0;
}
static unsigned device_command(Message *m) {
    int native = m->op == NativeDevice;
    unsigned major = native               ? m->c
                     : m->op == ReadDisk  ? IrpRead
                     : m->op == WriteDisk ? IrpWrite
                     : m->op == FlushDisk ? IrpFlush
                                          : IrpControl;
    if (major == IrpRead || major == IrpWrite) {
        if (native && (major == IrpRead ? m->n : m->b))
            return 87;
        return device_transfer(major, native && major == IrpRead ? m->b : m->n,
                               native ? ((u64)m->offset_high << 32) | m->a : ~1ul);
    }
    if (major == IrpFlush) {
        if (m->n || (native && m->b))
            return 87;
        if (!(bus.access & 2))
            return 5;
        queue_irp(major, 0, 0, 0);
        return 0;
    }
    if (major != IrpControl)
        return 87;
    unsigned error = check_control(m);
    if (!error)
        queue_irp(IrpControl, m->n, m->b, m->a);
    return error;
}
// The only user channel is blocked on this single IRP. Its handle
// table cannot close the event between validation and completion.
// Never send either event handle or object address to the driver.
static unsigned device_admit(Message *m) {
    SyncObject *event = 0;
    if (m->op == NativeDevice && m->device_event) {
        if (m->c == IrpFlush)
            return 87;
        unsigned error = transfer_event(0, m->device_event, &event);
        if (error)
            return error;
    }
    unsigned error = device_command(m);
    if (error)
        return error;
    if (event)
        event->signaled = 0;
    bus.event = event;
    return 0;
}
// The driver reads the persisted PDO before AddDevice. Only the app may
// query it after activation. Neither caller names a host or another node.
static void read_node_fields(Channel *c) {
    Message *m = &c->pending;
    if (!pnp_mode || !registry || bus.done || m->n != PnpFieldBytes)
        fail("invalid device property query", m->n);
    m->n = pack_pnp_fields(m->data, &registry->node);
    m->value = 1;
    respond(c);
}
static int device_user(Channel *c) {
    Message *m = &c->pending;
    if (m->op == QueryNodeFields && bus.ready) {
        read_node_fields(c);
        return 1;
    }
    if (m->op == QueryInterfaceClass) {
        if (!pnp_mode || !bus.ready || bus.done ||
            (m->n != sizeof bus.interface_class && m->n != PnpFieldQuery))
            fail("invalid device interface query", m->n);
        memcpy(m->data, bus.interface_class.data, sizeof bus.interface_class);
        if (m->n == PnpFieldQuery)
            m->n = sizeof bus.interface_class +
                   pack_pnp_fields(m->data + sizeof bus.interface_class, &bus.fields);
        m->value = 1;
        respond(c);
        return 1;
    }
    if (device_path(m) || m->op == NativeDeviceOpen) {
        unsigned error = check_open(m);
        if (!error) {
            bus.access = m->a;
            bus.share = m->b;
            bus.options = m->op == NativeDeviceOpen ? m->c : 32;
            bus.position = 0;
            queue_irp(IrpCreate, 0, 0, 0);
            return 1;
        }
        if (m->op == NativeDeviceOpen)
            m->a = 0; // No IRP was issued. Translate the broker error.
        m->value = ~0ul;
        m->error = error;
    } else if (m->op == DeviceControl || m->op == NativeDevice ||
               (device_range(m->value) &&
                (m->op == ReadDisk || m->op == WriteDisk || m->op == FlushDisk ||
                 m->op == SeekDisk || m->op == CursorDisk || m->op == CloseObject ||
                 m->op == CopyHandle || m->op == HandleAttributes))) {
        if (m->op == CopyHandle || m->op == HandleAttributes) {
            device_attributes(m);
        } else if (!device_handle(m->value)) {
            m->error = 6;
            m->value = 0;
        } else if (m->op == SeekDisk || m->op == CursorDisk) {
            unsigned error = device_seek(m);
            if (error)
                m->error = error;
            m->value = !error;
        } else if (m->op == CloseObject) {
            unsigned error = m->n ? 87 : drop_device_handle(m->value);
            if (!error && !bus.refs) {
                queue_irp(IrpCleanup, 0, 0, 0);
                return 1;
            }
            if (error)
                m->error = error;
            m->value = !error;
        } else {
            unsigned error = device_admit(m);
            if (!error)
                return 1;
            m->value = 0;
            m->error = error;
        }
    } else
        return 0;
    m->n = 0;
    respond(c);
    return 1;
}
static int debit_irp(Allowance *budget, unsigned input) {
    return input <= Chunk && debit(budget, IrpHeader + input);
}
static void issue_irp(void) {
    Channel *driver = channels + 1;
    if (!bus.busy || bus.sent || driver->pending.op != NextIrp)
        return;
    if (!debit_irp(&driver->budget, bus.input))
        fail("driver IRP dispatch budget or length", bus.input);
    Message *m = &driver->pending;
    m->value = bus.major;
    m->a = bus.access;
    m->b = bus.output;
    m->c = bus.major == IrpCreate ? bus.share | (bus.options << 16) : bus.code;
    m->requestor = channels[0].pid ? guest_pid(0) : 0;
    // Record both the position before dispatch and the requested offset.
    // A seek on a sibling handle can change the former between requests.
    encode(m->data, 8, bus.position);
    encode(m->data + 8, 8, bus.offset);
    m->n = IrpHeader + bus.input;
    if (bus.input)
        memcpy(m->data + IrpHeader, channels[0].pending.data, bus.input);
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
    int native = a->op == NativeDevice;
    int opening = a->op == NativeDeviceOpen;
    u32 status = native || opening ? m->a : dos_status(m->a);
    if (!status && (bus.major == IrpRead || bus.major == IrpWrite))
        bus.position = bus.offset + m->b;
    bus.busy = 0;
    bus.deadline = 0;
    if (bus.major == IrpCleanup || bus.major == IrpClose) {
        if (status)
            fail("device cleanup", status);
        if (bus.major == IrpCleanup) {
            queue_irp(IrpClose, 0, 0, 0);
            return;
        }
        bus.access = 0;
        if (!app->pid) {
            queue_irp(UnloadDriver, 0, 0, 0);
            return;
        }
    }
    if (!app->pid || !a->op)
        fail("missing device caller", bus.major);
    if (native) {
        a->n = m->n;
        a->a = status;
        a->b = m->b;
        if (m->n)
            memcpy(a->data, m->data, m->n);
        a->value = 1; // Completed IRP. Its status is returned verbatim in a.
        if (bus.event) {
            signal_wait_target(bus.event);
            bus.event = 0;
        }
        respond(app);
        return;
    }
    a->n = m->b;
    if (m->n)
        memcpy(a->data, m->data, m->n);
    a->value = !status;
    if (bus.major == IrpCreate) {
        if (status)
            a->value = ~0ul;
        else if (!(a->value = add_device_handle(a->inherit)))
            fail("device handle allocation", bus.opened);
    }
    if (opening)
        a->a = status;
    else if (status)
        a->error = status;
    respond(app);
}
static void device_driver(Channel *driver) {
    Message *m = &driver->pending;
    unsigned reply = 1;
    if (m->op == QueryNodeFields && !bus.ready) {
        read_node_fields(driver);
        return;
    }
    if (m->op == PublishNodeFields) {
        PnpFields next;
        if (!pnp_mode || !registry || bus.done ||
            (bus.ready && (!bus.busy || !bus.sent || bus.major == UnloadDriver)) ||
            !unpack_pnp_fields(&next, m->data, m->n))
            fail("invalid device property update", m->n);
        if (!value_room(&next, registry->values, 0, 0, 0))
            reply = 0;
        else {
            registry->node = next;
            state_dirty = 1;
        }
    } else if (!bus.ready) {
        if (service_mode) {
            if (!scm.released || scm.status[1] != ServiceStarting ||
                channels[0].pending.op != ScStart)
                fail("driver outside service start", m->op);
            if (!scm.connected) {
                if (m->op != ScName || service_worker(1, m, m->n))
                    fail("driver service name", m->op);
                scm.connected = 1;
                respond(driver);
                return;
            }
            // An unsuccessful DriverEntry does not get an Unload callback.
            if (m->op == DeviceReady && !m->n && m->value <= 0xffffffffu && (m->value >> 31)) {
                driver_stopped(dos_status(m->value));
                m->value = 2;
                respond(driver);
                return;
            }
        }
        if (m->op != DeviceReady || m->value || m->a < 0x8000 || m->a > 0xffff || !channels[0].pid)
            fail("invalid virtual device", m->a);
        if (pnp_mode) {
            if (m->b || m->n < sizeof bus.interface_class ||
                !unpack_pnp_fields(&bus.fields, m->data + sizeof bus.interface_class,
                                   m->n - sizeof bus.interface_class))
                fail("invalid device interface class", m->n);
            memcpy(bus.interface_class.data, m->data, sizeof bus.interface_class);
        } else if (m->b > m->n || !parse_units(&bus.name, m->data, m->b, 1) ||
                   !parse_units(&bus.device, m->data + m->b, m->n - m->b, 1))
            fail("invalid virtual device names", m->n);
        bus.type = m->a;
        bus.ready = 1;
        bus.deadline = 0;
        if (service_mode) {
            scm.registered = 1;
            scm.status[1] = ServiceRunning;
            scm.status[2] = 1;
            scm.status[6] = 0;
            sc_complete(0);
        } else if (!exact(Write, channels[0].reply[1], "!", 1))
            fail("device handshake", 0);
    } else if (m->op == NextIrp && !bus.done && m->n == IrpHeader + Chunk) {
        return;
    } else if (m->op == PublishInterfaceFields) {
        if (!pnp_mode || bus.done || !bus.busy || !bus.sent || bus.major == UnloadDriver ||
            !unpack_pnp_fields(&bus.fields, m->data, m->n))
            fail("invalid interface property update", m->n);
    } else if (m->op == CompleteIrp) {
        complete_irp(m);
    } else if (m->op == DriverDone && !m->n && bus.major == UnloadDriver && bus.busy && bus.sent) {
        bus.done = 1;
        bus.busy = 0;
        bus.deadline = 0;
        if (service_mode && channels[0].pid) {
            if (scm.status[1] != ServiceStopping || channels[0].pending.op != ScControl)
                fail("unsolicited service unload", scm.status[1]);
            driver_stopped(0);
            reply = 2;
        }
    } else
        fail("driver protocol", m->op);
    m->n = 0;
    m->value = reply;
    respond(driver);
}
static void device_disconnect(unsigned owner, int code) {
    if (!device_mode)
        return;
    if (service_mode && !scm.released) {
        if (owner && (channels[0].pid || code))
            fail("unexpected idle driver exit", code);
        return;
    }
    if (owner) {
        if (!bus.done || code)
            fail("abnormal driver exit", code);
        return;
    }
    if (!bus.ready || bus.busy)
        fail("application exit during device I/O", code);
    int open = !!bus.refs;
    bus.refs = 0;
    memset(bus.flags, 0, sizeof bus.flags);
    queue_irp(open ? IrpCleanup : UnloadDriver, 0, 0, 0);
}
