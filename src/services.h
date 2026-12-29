static struct {
    unsigned active, thread, stopped;
    u64 handler, context, return_pc;
} dispatcher;
#include "sharedhost.h"
static unsigned package_request;

static u64 start_dispatcher(u64 table) {
    if (!service_mode || (process_id != guest_pid(1) &&
        !((start_installed || boot_network) && process_id == guest_pid(2)) &&
        !(split_network && process_id == guest_pid(peer_slot()))))
        return error(1063);
    if (dispatcher.active || running || nesting || in_callback)
        return error(1056);
    if (service_group.count)
        return shared_dispatcher(table);
    if (!table || !load(table, 8) || !load(table + 8, 8) || load(table + 16, 8) ||
        load(table + 24, 8))
        return error(13);
    Message name = {.op = ScName, .n = NameUnits * 2};
    if (!rpc(&name))
        return 0;
    u64 args[] = {0, 0, load(table + 8, 8), 1, 0, 0};
    u64 thread = create_thread(args);
    if (!thread)
        return 0;
    unsigned index = (thread - ThreadHandle) / 4;
    close_thread(thread);
    // Keep the argument vector below the thread's TLS vector and outside
    // its stack. ServiceMain sees argc=1 and its registered name in argv[0].
    u64 argv = TEB_AT(index) + 0x2400;
    save(argv, 8, argv + 16);
    save(argv + 8, 8, 0);
    memcpy(access_at(argv + 16, name.n, W), name.data, name.n);
    threads[index].second = argv;
    Message start = {.op = ScDispatch};
    if (!rpc(&start))
        fail("service dispatcher connection", last_error);
    dispatcher.active = 1;
    dispatcher.thread = index;
    block_until(CONTROL_WAIT, 0, 0xffffffffu);
    return 1;
}
static void dispatch_command(void) {
    if (service_group.count) {
        shared_command();
        return;
    }
    if (service_command == 0xffffffffu) {
        if (threads[dispatcher.thread].state != Terminated) {
            block_until(0, dispatcher.thread, 0xffffffffu);
            return;
        }
        pc = dispatcher.return_pc;
        reg[0] = 1;
        service_command = dispatcher.active = 0;
        return;
    }
    if (!service_command || !dispatcher.handler)
        fail("unexpected service control", service_command);
    u32 result = call_guest4(dispatcher.handler, service_command, 0, 0, dispatcher.context);
    service_command = 0;
    Message reply = {.op = ScAcknowledge, .a = result};
    if (!rpc(&reply))
        fail("service control acknowledgement", last_error);
    block_until(CONTROL_WAIT, 0, 0xffffffffu);
}
static u64 create_service(const u64 *a) {
    if (!a[1] || !a[7])
        return error(87);
    if ((u32)a[4] != service_type() || ((u32)a[5] != 3 && (u32)a[5] != 2) ||
        (device_mode && (a[2] || (u32)a[5] != 3)) || (u32)a[6] != 1 || a[8] || a[9] || a[10] ||
        a[11] || a[12])
        return error(50);
    Message msg = {.op = ScCreate, .value = a[0], .a = a[3], .c = a[4]};
    name_argument(&msg, a[1]);
    msg.b = msg.n;
    // This prefix is entirely virtual. The leaf is checked against the
    // launcher's single selected PE. No guest-controlled path is opened.
    const u16 *prefix = u"C:\\Inchiki\\";
    u64 path = a[7];
    while (*prefix) {
        if (load(path, 2) != *prefix++)
            return error(2);
        path += 2;
    }
    Message alias = {.op = ScCreate};
    name_argument(&alias, path);
    memcpy(msg.data + msg.n, alias.data, alias.n);
    msg.n += alias.n;
    if (!device_mode) {
        msg.view = (u32)a[5] << 16;
        if (a[2] && load(a[2], 2)) {
            name_argument(&alias, a[2]);
            memcpy(msg.data + msg.n, alias.data, alias.n);
            msg.n += alias.n;
            msg.view |= alias.n;
        }
    }
    return rpc(&msg);
}
static u64 service_api(unsigned id, const u64 *a) {
    Message m = {.value = a[0]};
    // Only the installing ServiceMain thread can issue these queries.
    // The broker independently checks its current request and access mask.
    if (system_services && process_id == 8 && package_request &&
        running == service_threads[InstallerPort].thread &&
        (id == ApiOpenSCManagerW || id == ApiOpenServiceW || id == ApiCloseServiceHandle ||
         id == ApiQueryServiceStatus || id == ApiQueryServiceStatusEx ||
         (install_catalog && (id == ApiQueryServiceConfigW || id == ApiQueryServiceConfig2W))))
        m.c = package_request;
    switch (id) {
    case ApiOpenSCManagerW:
        if (a[0] || a[1])
            return error(50);
        m.op = ScManager;
        m.a = a[2];
        return rpc(&m);
    case ApiOpenServiceW:
        m.op = ScOpen;
        m.a = a[2];
        name_argument(&m, a[1]);
        m.b = m.n;
        return rpc(&m);
    case ApiCreateServiceW:
        return create_service(a);
    case ApiDeleteService:
        m.op = ScDelete;
        return rpc(&m);
    case ApiCloseServiceHandle:
        m.op = ScClose;
        return rpc(&m);
    case ApiStartServiceW:
        if ((u32)a[1] || a[2])
            return error(50);
        m.op = ScStart;
        return rpc(&m);
    case ApiChangeServiceConfig2W: {
        if ((u32)a[1] != 1)
            return error(50);
        if (!a[2])
            return error(87);
        u64 text = load(a[2], 8);
        m.op = ScConfig;
        m.view = text ? ChangeDescription : KeepDescription;
        if (text) {
            for (unsigned i = 0;; i++) {
                u32 ch = load(text + i * 2, 2);
                if (!ch)
                    break;
                if (i >= NameUnits - 1)
                    return error(87);
                encode(m.data + m.n, 2, ch);
                m.n += 2;
            }
        }
        return rpc(&m);
    }
    case ApiQueryServiceConfig2W: {
        switch ((u32)a[1]) {
        case 1: m.view = ServiceDescription; break;
        case 3: m.view = ReadDelay; break;
        case 4: m.view = ReadFailureFlag; break;
        case 5: m.view = ReadServiceSid; break;
        case 12: m.view = ReadProtection; break;
        default:
            if (!install_catalog || !m.c)
                return error(50);
            m.view = ReadUnknown;
            break;
        }
        if (!a[4] || (!a[2] && (u32)a[3]))
            return error(87);
        access_at(a[4], 4, W);
        m.op = ScConfig;
        m.a = (u32)a[3];
        if (!rpc(&m)) {
            if (m.error == 122)
                save(a[4], 4, m.b);
            return 0;
        }
        if (sc_number_view(m.view)) {
            if (m.n != 4 || (u32)a[3] < 4 || !a[2])
                fail("invalid scalar service configuration", m.n);
            memcpy(access_at(a[2], 4, W), m.data, 4);
            return 1;
        }
        if (m.n < 8 || m.n > (u32)a[3] || !a[2] || (m.n & 1) || m.n > 8 + 2 * NameUnits ||
            decode(m.data, 8) != (m.n == 8 ? 0 : 8) || (m.n > 8 && decode(m.data + m.n - 2, 2)))
            fail("invalid service description", m.n);
        if (m.n > 8)
            encode(m.data, 8, a[2] + 8);
        memcpy(access_at(a[2], m.n, W), m.data, m.n);
        return 1;
    }
    case ApiQueryServiceConfigW: {
        if (!a[3] || (!a[1] && (u32)a[2]))
            return error(87);
        access_at(a[3], 4, W);
        m.op = ScConfig;
        m.a = a[2];
        if (!rpc(&m)) {
            if (m.error == 122)
                save(a[3], 4, m.b);
            return 0;
        }
        if (m.n < 64 || !a[1] || m.n > (u32)a[2])
            fail("invalid service configuration length", m.n);
        unsigned fields[] = {16, 24, 40, 48, 56};
        for (unsigned i = 0; i < sizeof(fields) / sizeof(*fields); i++) {
            u8 *field = m.data + fields[i];
            u64 offset = decode(field, 8);
            if (!offset)
                continue;
            if (offset < 64 || (offset & 1) || offset > m.n - 2)
                fail("invalid service string offset", offset);
            encode(field, 8, a[1] + offset);
        }
        memcpy(access_at(a[1], m.n, W), m.data, m.n);
        return 1;
    }
    case ApiQueryServiceStatus:
    case ApiQueryServiceStatusEx:
    case ApiControlService: {
        int extended = id == ApiQueryServiceStatusEx;
        if (extended) {
            if ((u32)a[1] || !a[4])
                return error(87);
            if ((u32)a[3] < 36) {
                save(a[4], 4, 36);
                return error(122);
            }
        }
        u64 out = id == ApiQueryServiceStatus ? a[1] : a[2];
        if (!out)
            return error(87);
        m.op = id == ApiControlService ? ScControl : ScQuery;
        m.a = id == ApiControlService ? a[1] : 0;
        m.n = extended ? 36 : 28;
        u8 *p = access_at(out, m.n, W);
        if (!rpc(&m))
            return 0;
        memcpy(p, m.data, m.n);
        return 1;
    }
    case ApiStartServiceCtrlDispatcherW:
        return start_dispatcher(a[0]);
    case ApiRegisterServiceCtrlHandlerExW:
        if (!dispatcher.active || !a[1])
            return error(1063);
        access_at(a[1], arm ? 4 : 1, X);
        m.op = ScRegister;
        name_argument(&m, a[0]);
        if (!rpc(&m))
            return 0;
        if (service_group.count) {
            if (m.value - GroupStatus >= service_group.count)
                fail("invalid shared service status handle", m.value);
            ServiceThread *s = &service_threads[m.value - GroupStatus];
            s->handler = a[1];
            s->context = a[2];
            return m.value;
        }
        dispatcher.handler = a[1];
        dispatcher.context = a[2];
        return m.value;
    case ApiSetServiceStatus:
        m.op = ScReport;
        m.n = 28;
        memcpy(m.data, access_at(a[1], 28, R), 28);
        if (!rpc(&m))
            return 0;
        if (service_group.count) {
            unsigned index = a[0] - GroupStatus;
            if (index >= service_group.count)
                fail("invalid service report", a[0]);
            service_threads[index].stopped = load(a[1] + 4, 4) == ServiceStopped;
        } else
            dispatcher.stopped = load(a[1] + 4, 4) == ServiceStopped;
        return 1;
    default:
        fail("service operation", id);
    }
}
