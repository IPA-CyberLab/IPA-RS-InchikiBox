// The I/O model uses guest integers for every kernel address. Only the
// driver interpreter can reach these ranges. None is host-executable.
#define KDRIVER (DRIVER_POOL + 0x000)
#define KREGISTRY (DRIVER_POOL + 0x200)
#define KDEVICE (DRIVER_POOL + 0x400)
#define KFILE (DRIVER_POOL + 0x600)
#define KSECURITY (DRIVER_POOL + 0x800)
#define KPDO (DRIVER_POOL + 0xa00)
#define KDRVEXT (DRIVER_POOL + 0xc00)
#define KINTERFACE (DRIVER_POOL + 0xd00)
#define KEXTENSION (DRIVER_POOL + 0x1000)
#define KIRP (DRIVER_POOL + 0x2000)
#define KLOCATION (KIRP + 0xd0)
#define KPOOL (DRIVER_POOL + 0x2200)
enum { KernelSlots = 8, KernelSlotBytes = 256 };
_Static_assert(0xd0 + 2 * 0x48 <= 0x200 && 0x2200 + KernelSlots * KernelSlotBytes <= 0x3000,
               "private pool between IRP and buffered data");
#define KBUFFER (DRIVER_POOL + 0x3000)
static struct {
    u8 arena[0x4000];
    unsigned pool_size[KernelSlots];
    u32 pool_tag[KernelSlots];
    Name device, link;
    ComGuid interface_class;
    PnpFields fields, node;
    unsigned phase, attached, registered, allocated, enabled, forwarded, pnp_irp;
    unsigned installed, linked, extension, active, buffer, completed;
    u32 status, requestor, creating;
    u64 information;
} driver;
static int inside(u64 base, unsigned size, u64 address, u64 length) {
    return length && address - base < size && length <= size - (address - base);
}
static u8 *driver_address(u64 address, u64 n, int mode) {
    if (!driver_worker || (mode & X))
        fail("invalid driver address", address);
    int valid = inside(KDRIVER, 0x150, address, n) || inside(KREGISTRY, 0x200, address, n);
    if (pnp_mode)
        valid |= inside(KPDO, 0x150, address, n) || inside(KDRVEXT, 16, address, n) ||
                 (driver.allocated && inside(KINTERFACE, PnpBytes + 2, address, n));
    if (address - KPOOL < KernelSlots * KernelSlotBytes) {
        unsigned index = (address - KPOOL) / KernelSlotBytes;
        valid |= inside(KPOOL + index * KernelSlotBytes, driver.pool_size[index], address, n);
    }
    if (driver.installed)
        valid |=
            inside(KDEVICE, 0x150, address, n) || inside(KEXTENSION, driver.extension, address, n);
    if (driver.active && !driver.completed)
        valid |= (driver.creating && inside(KSECURITY, 24, address, n)) ||
                 inside(KIRP, 0xd0 + 0x48 * (1 + pnp_mode), address, n) ||
                 inside(KBUFFER, driver.buffer, address, n) ||
                 (!driver.pnp_irp && inside(KFILE, 0xd8, address, n));
    if (!valid)
        fail("driver object bounds or lifetime", address);
    return driver.arena + (address - DRIVER_POOL);
}
// Each allocation is a separate non-executable guest region. Keep its
// extent outside guest memory, including for empty interface lists.
static u64 kernel_allocate(u64 n, u32 tag) {
    if (!n || n > KernelSlotBytes)
        return 0;
    for (unsigned i = 0; i < KernelSlots; ++i)
        if (!driver.pool_size[i]) {
            u64 allocation = KPOOL + i * KernelSlotBytes;
            driver.pool_size[i] = n;
            driver.pool_tag[i] = tag;
            memset(access_at(allocation, n, W), 0, n);
            return allocation;
        }
    return 0;
}
static void kernel_release(u64 address, u32 tag, int tagged) {
    if (address - KPOOL >= KernelSlots * KernelSlotBytes || (address - KPOOL) % KernelSlotBytes)
        fail("unknown kernel allocation", address);
    unsigned i = (address - KPOOL) / KernelSlotBytes;
    unsigned n = driver.pool_size[i];
    if (!n)
        fail("inactive kernel allocation", address);
    if (tagged && (!tag || driver.pool_tag[i] != tag))
        fail("kernel pool tag mismatch", address);
    memset(access_at(address, n, W), 0, n);
    driver.pool_tag[i] = 0;
    driver.pool_size[i] = 0;
}
static void init_string(u64 target, u64 source) {
    unsigned n = 0;
    if (source)
        while (n < 0xfffc && load(source + n, 2))
            n += 2;
    save(target, 2, n);
    save(target + 2, 2, source ? n + 2 : 0);
    save(target + 8, 8, source);
}
static int kernel_name(Name *name, u64 string, const char *prefix) {
    if (!string)
        return 0;
    unsigned bytes = load(string, 2);
    u64 text = load(string + 8, 8);
    if (!text || bytes > load(string + 2, 2) || bytes % 2)
        return 0;
    while (*prefix) {
        if (bytes < 2 || load(text, 2) != (u8)*prefix++)
            return 0;
        bytes -= 2;
        text += 2;
    }
    return bytes && bytes < 2 * NameUnits && parse_units(name, access_at(text, bytes, R), bytes, 0);
}
static u64 call_driver(u64 fn, u64 first, u64 second);
#include "pnpdriver.h"
static u64 create_device(const u64 *a) {
    Name name = {0};
    if (a[0] != KDRIVER || !a[6] ||
        (pnp_mode ? a[2] || driver.phase != PnpAdding : !kernel_name(&name, a[2], "\\Device\\")))
        return 0xc000000d;
    if (driver.installed)
        return 0xc0000035;
    if ((u32)a[1] > Page || (u32)a[3] < 0x8000 || (u32)a[3] > 0xffff || (u32)a[4] != 0x100 ||
        (u8)a[5] != !pnp_mode)
        return 0xc00000bb;
    access_at(a[6], 8, W);
    driver.device = name;
    driver.installed = 1;
    driver.extension = a[1];
    memset(access_at(KDEVICE, 0x150, W), 0, 0x150);
    if (driver.extension)
        memset(access_at(KEXTENSION, driver.extension, W), 0, driver.extension);
    save(KDRIVER + 8, 8, KDEVICE);
    save(KDEVICE, 2, 3);
    save(KDEVICE + 2, 2, 0x150 + driver.extension);
    save(KDEVICE + 8, 8, KDRIVER);
    save(KDEVICE + 48, 4, pnp_mode ? 0x80 : 0x88); // FDO inherits exclusivity from PDO.
    save(KDEVICE + 52, 4, (u32)a[4]);
    save(KDEVICE + 64, 8, driver.extension ? KEXTENSION : 0);
    save(KDEVICE + 72, 4, (u32)a[3]);
    save(KDEVICE + 76, 1, 1);
    save(a[6], 8, KDEVICE);
    return 0;
}
static u64 driver_api(unsigned id, const u64 *a) {
    if (!driver_worker)
        fail("kernel gate from application", id);
    Name link = {0}, target = {0};
    switch (id) {
    case ApiRtlInitUnicodeString:
        init_string(a[0], a[1]);
        return 0;
    case ApiExAllocatePool2:
        // No executable, uninitialized, quota or session allocations.
        // Each accepted type uses zeroed private bytes at PASSIVE_LEVEL.
        if (a[0] & 0x20)
            fail("ExAllocatePool2 exception policy unsupported", a[0]);
        if ((a[0] != 0x40 && a[0] != 0x100) || !(u32)a[2])
            return 0;
        return kernel_allocate(a[1], a[2]);
    case ApiExFreePoolWithTag:
    case ApiExFreePool:
        kernel_release(a[0], id == ApiExFreePoolWithTag ? a[1] : 0, id == ApiExFreePoolWithTag);
        return 0;
    case ApiIoCreateDevice:
        return create_device(a);
    case ApiIoCreateSymbolicLink:
        if (pnp_mode)
            return 0xc00000bb;
        if (!kernel_name(&link, a[0], "\\DosDevices\\") ||
            !kernel_name(&target, a[1], "\\Device\\"))
            return 0xc000000d;
        if (!driver.installed || !same_name(&target, &driver.device))
            return 0xc0000034;
        if (driver.linked)
            return 0xc0000035;
        driver.link = link;
        driver.linked = 1;
        return 0;
    case ApiIoDeleteSymbolicLink:
        if (!driver.linked || !kernel_name(&link, a[0], "\\DosDevices\\") ||
            !same_name(&link, &driver.link))
            return 0xc0000034;
        driver.linked = 0;
        return 0;
    case ApiIoDeleteDevice:
        if (!driver.installed || driver.attached || driver.linked || a[0] != KDEVICE ||
            (driver.active && !(driver.phase == PnpRemoving && driver.completed)))
            fail("invalid IoDeleteDevice", a[0]);
        driver.installed = 0;
        save(KDRIVER + 8, 8, 0);
        return 0;
    case ApiIoGetRequestorProcessId:
        if (!driver.active || driver.completed || a[0] != KIRP)
            fail("invalid requestor IRP", a[0]);
        return driver.requestor;
    case ApiIofCompleteRequest:
        if (!driver.active || driver.completed || a[0] != KIRP || (u8)a[1])
            fail("invalid or repeated IofCompleteRequest", a[0]);
        driver.status = load(KIRP + 48, 4);
        driver.information = load(KIRP + 56, 8);
        driver.completed = 1;
        return 0;
    default:
        return pnp_kernel(id, a);
    }
}
static u64 call_driver(u64 fn, u64 first, u64 second) {
    if (!fn || (arm && (fn & 3)))
        fail("invalid driver callback", fn);
    access_at(fn, arm ? 4 : 1, X);
    return call_guest4(fn, first, second, 0, 0);
}
static void dispatch_irp(const Message *m, u64 position, u64 offset) {
    if (m->value > 27 || m->n > Chunk || m->b > Chunk)
        fail("driver request bounds", m->value);
    unsigned major = m->value;
    if (major == IrpPnp || (pnp_mode && driver.phase != PnpOnline))
        fail("unexpected device request", major);
    unsigned depth = 1 + pnp_mode;
    u64 location = KLOCATION + (depth - 1) * 0x48;
    u64 fn = load(KDRIVER + 112 + 8 * major, 8);
    driver.active = 1;
    driver.completed = 0;
    driver.requestor = m->requestor;
    driver.creating = major == IrpCreate;
    driver.buffer = m->n > m->b ? m->n : m->b;
    unsigned packet_size = 0xd0 + 0x48 * depth;
    memset(access_at(KIRP, packet_size, W), 0, packet_size);
    if (major == IrpCreate) {
        memset(access_at(KFILE, 0xd8, W), 0, 0xd8);
        save(KFILE, 2, 5);
        save(KFILE + 2, 2, 0xd8);
        save(KFILE + 8, 8, KDEVICE);
        unsigned options = m->c >> 16;
        // Populate the access and share bytes of FILE_OBJECT separately.
        save(KFILE + 74, 1, !!(m->a & 1));
        save(KFILE + 75, 1, !!(m->a & 2));
        for (unsigned i = 0; i < 3; i++)
            save(KFILE + 77 + i, 1, (m->c >> i) & 1);
        save(KFILE + 80, 4, 2); // FO_SYNCHRONOUS_IO
        memset(access_at(KSECURITY, 24, W), 0, 24);
        save(KSECURITY + 16, 4, m->a);
        save(KSECURITY + 20, 4, options);
        save(location + 8, 8, KSECURITY);
        save(location + 16, 4, (1u << 24) | options); // FILE_OPEN | FILE_SYNCHRONOUS_IO_NONALERT
        save(location + 26, 2, m->c);
    }
    save(KFILE + 104, 8, position);
    save(KIRP, 2, 6);
    save(KIRP + 2, 2, packet_size);
    if (driver.buffer) {
        u8 *data = access_at(KBUFFER, driver.buffer, W);
        memset(data, 0, driver.buffer);
        memcpy(data, m->data, m->n);
        save(KIRP + 16, 4, 0x30 | (m->b ? 0x40 : 0));
        save(KIRP + 24, 8, KBUFFER);
    }
    save(KIRP + 48, 4, 0xffffffffu);
    save(KIRP + 64, 1, 1); // UserMode
    save(KIRP + 66, 1, depth);
    save(KIRP + 67, 1, depth);
    save(KIRP + 184, 8, location);
    save(KIRP + 192, 8, KFILE);
    save(location, 1, major);
    save(location + 40, 8, KDEVICE);
    save(location + 48, 8, KFILE);
    if (major == IrpControl) {
        save(location + 8, 4, m->b);
        save(location + 16, 4, m->n);
        save(location + 24, 4, m->c);
    } else if (major == IrpRead || major == IrpWrite) {
        save(location + 8, 4, driver.buffer);
        save(location + 24, 8, offset);
    }
    if (fn) {
        u32 status = call_driver(fn, KDEVICE, KIRP);
        if (status == 0x103 || !driver.completed || status != driver.status)
            fail("incomplete, pending or inconsistent IRP", status);
    } else {
        driver.status = 0xc0000010u;
        driver.information = 0;
    }
    driver.active = 0;
    if (driver.information > (major == IrpWrite ? m->n : m->b) ||
        (driver.status && driver.information))
        fail("invalid IoStatus.Information", driver.information);
    Message done = {.op = CompleteIrp, .value = major, .a = driver.status, .b = driver.information};
    if (major != IrpWrite) {
        done.n = done.b;
        memcpy(done.data, driver.arena + (KBUFFER - DRIVER_POOL), done.n);
    }
    if (!rpc(&done))
        fail("driver completion refused", major);
}
static unsigned driver_cycle(void) {
    static const u16 prefix[] = u"\\Registry\\Machine\\System\\CurrentControlSet\\Services\\";
    static const u16 direct[] = u"VirtualDevice";
    _Static_assert(sizeof prefix + NameUnits * 2 + 16 <= 0x200, "registry name capacity");
    u64 text = KREGISTRY + 16;
    memcpy(access_at(text, sizeof prefix - 2, W), prefix, sizeof prefix - 2);
    text += sizeof prefix - 2;
    if (service_mode) {
        Message m = {.op = ScName, .n = NameUnits * 2};
        if (!rpc(&m) || m.n < 4 || (m.n & 1) || decode(m.data + m.n - 2, 2))
            fail("driver service path", m.n);
        memcpy(access_at(text, m.n, W), m.data, m.n);
    } else
        memcpy(access_at(text, sizeof direct, W), direct, sizeof direct);
    init_string(KREGISTRY, KREGISTRY + 16);
    save(KDRIVER, 2, 4);
    save(KDRIVER + 2, 2, 0x150);
    save(KDRIVER + 24, 8, exe.va);
    save(KDRIVER + 88, 8, pc);
    if (pnp_mode)
        pnp_entry();
    u32 status = call_driver(pc, KDRIVER, KREGISTRY);
    if (service_mode && (status >> 31)) {
        Message rejected = {.op = DeviceReady, .value = status};
        return rpc(&rejected);
    }
    if (status)
        fail("DriverEntry", status);
    if (pnp_mode)
        pnp_start();
    else if (!driver.installed || !driver.linked)
        fail("device registration", status);
    else if ((load(KDEVICE + 48, 4) & (0x80 | 0x10 | 8 | 4)) != (8 | 4))
        fail("need exclusive buffered device", load(KDEVICE + 48, 4));
    Message ready = {.op = DeviceReady, .a = load(KDEVICE + 72, 4)};
    if (pnp_mode) {
        ready.n = sizeof driver.interface_class;
        memcpy(ready.data, driver.interface_class.data, ready.n);
        ready.n += pack_pnp_fields(ready.data + ready.n, &driver.fields);
    } else {
        for (unsigned i = 0; i < NameUnits && driver.link.ch[i]; i++) {
            encode(ready.data + ready.n, 2, driver.link.ch[i]);
            ready.n += 2;
        }
        ready.b = ready.n;
        for (unsigned i = 0; i < NameUnits && driver.device.ch[i]; i++) {
            encode(ready.data + ready.n, 2, driver.device.ch[i]);
            ready.n += 2;
        }
    }
    if (!rpc(&ready))
        fail("device registration", ready.a);
    for (;;) {
        Message m = {.op = NextIrp, .n = Chunk + IrpHeader};
        if (rpc(&m) == UnloadDriver)
            break;
        if (m.n < IrpHeader)
            fail("missing IRP offsets", m.n);
        u64 position = decode(m.data, 8), offset = decode(m.data + 8, 8);
        m.n -= IrpHeader;
        memmove(m.data, m.data + IrpHeader, m.n);
        dispatch_irp(&m, position, offset);
    }
    if (pnp_mode)
        pnp_dispatch(1);
    call_driver(load(KDRIVER + 104, 8), KDRIVER, 0);
    for (unsigned i = 0; i < KernelSlots; ++i)
        if (driver.pool_size[i])
            fail("driver left pool allocation active", KPOOL + i * KernelSlotBytes);
    if (driver.installed || driver.linked)
        fail("driver left device or link active", KDEVICE);
    Message done = {.op = DriverDone};
    return rpc(&done);
}
static void driver_pages(u8 *to, const u8 *from) {
    for (unsigned i = 0; i < exe.extent; i += Page)
        if (dense_mode(&exe, i / Page) & W)
            memcpy(to + i, from + i, Page);
}
static _Noreturn void run_driver(u8 *spare) {
    driver_access = driver_address;
    // The controller's unused mapping is private to this worker. Preserve
    // writable pages *after* relocations without remapping executable memory.
    GuestThread initial = {.started = 1};
    if (service_mode) {
        driver_pages(spare, exe.bytes);
        switch_out(&initial);
    }
    for (;;) {
        unsigned reply = driver_cycle();
        if (reply == 1)
            quit(0);
        if (reply != 2 || !service_mode)
            fail("driver service completion", reply);
        // Reuse the same restricted worker, only for this one pinned SYS.
        // Never reset instruction, wall-time or session I/O quotas here.
        char next;
        if (!exact(Read, replies[0], &next, 1))
            quit(255);
        if (next == '-')
            quit(0);
        if (next != '!')
            fail("driver service restart", (u8)next);
        driver_pages(exe.bytes, spare);
        memset(&driver, 0, sizeof driver);
        memset(stack, 0, sizeof stack);
        memset(environment, 0, sizeof environment);
        exclusive_bytes = 0;
        switch_in(&initial);
    }
}
static u64 device_io(const u64 *a) {
    u32 input = a[3], output = a[5];
    if (a[7] || !a[6] || (input && !a[2]) || (output && !a[4]) || input > Chunk || output > Chunk)
        return error(87);
    save(a[6], 4, 0);
    io_buffer(a[2], input, R);
    io_buffer(a[4], output, W);
    Message m = {.op = DeviceControl, .value = a[0], .a = a[1], .n = input, .b = output};
    copy_buffer(a[2], m.data, input, R);
    if (!rpc(&m))
        return 0;
    copy_buffer(a[4], m.data, m.n, W);
    save(a[6], 4, m.n);
    return 1;
}
