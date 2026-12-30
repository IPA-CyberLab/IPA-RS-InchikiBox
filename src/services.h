static struct {
    unsigned active, thread, stopped, wide, basic;
    u64 handler, context, return_pc;
} dispatcher;
#include "scstrings.h"
// ServiceMain sees one registered name and a final null pointer. Its
// encoding follows the dispatcher API, independently of the handler API.
static void service_arguments(unsigned index, const u8 *name, unsigned bytes, int wide) {
    if (bytes < 4 || bytes > 2 * NameUnits || (bytes & 1) || little16(name + bytes - 2))
        fail("invalid service argument", bytes);
    u64 argv = TEB_AT(index) + 0x2400;
    save(argv, 8, argv + 16);
    save(argv + 8, 8, 0);
    if (wide)
        memcpy(access_at(argv + 16, bytes, W), name, bytes);
    else {
        u8 text[2 * NameUnits];
        unsigned length = ansi_bytes(name, bytes, text);
        memcpy(access_at(argv + 16, length, W), text, length);
    }
    threads[index].second = argv;
}
// Handler is VOID WINAPI(DWORD). Only HandlerEx supplies a reply code.
// Always deliver the control on the dispatcher thread before acknowledging.
static u32 service_invoke(u64 handler, int basic, u32 code, u64 context) {
    u32 result = call_guest4(handler, code, 0, 0, basic ? 0 : context);
    return basic ? 0 : result;
}
#include "sharedhost.h"
static unsigned package_request;

static u64 start_dispatcher(u64 table, int wide) {
    if (!service_mode || (process_id != guest_pid(1) &&
        !((start_installed || boot_network) && process_id == guest_pid(2)) &&
        !(split_network && process_id == guest_pid(peer_slot()))))
        return error(1063);
    if (dispatcher.active || running || nesting || in_callback)
        return error(1056);
    if (service_group.count)
        return shared_dispatcher(table, wide);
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
    service_arguments(index, name.data, name.n, wide);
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
    u32 result =
        service_invoke(dispatcher.handler, dispatcher.basic, service_command, dispatcher.context);
    service_command = 0;
    Message reply = {.op = ScAcknowledge, .a = result};
    if (!rpc(&reply))
        fail("service control acknowledgement", last_error);
    block_until(CONTROL_WAIT, 0, 0xffffffffu);
}
#include "scenum.h"
static u64 create_service(const u64 *a, int wide) {
    if (!a[1] || !a[7])
        return error(87);
    if ((u32)a[4] != service_type() || ((u32)a[5] != 3 && (u32)a[5] != 2) ||
        (device_mode && (a[2] || (u32)a[5] != 3)) || (u32)a[6] != 1 || a[8] || a[9] || a[10] ||
        a[11] || a[12])
        return error(50);
    Message msg = {.op = ScCreate, .value = a[0], .a = a[3], .c = a[4]};
    if (!sc_text(&msg, a[1], wide))
        return 0;
    msg.b = msg.n;
    // This prefix is entirely virtual. The leaf is checked against the
    // launcher's single selected PE. No guest-controlled path is opened.
    const u16 *prefix = u"C:\\Inchiki\\";
    u64 path = a[7];
    unsigned width = wide ? 2 : 1;
    while (*prefix) {
        if (load(path, width) != *prefix++)
            return error(2);
        path += width;
    }
    Message alias = {.op = ScCreate};
    if (!sc_text(&alias, path, wide))
        return 0;
    memcpy(msg.data + msg.n, alias.data, alias.n);
    msg.n += alias.n;
    if (!device_mode) {
        msg.view = (u32)a[5] << 16;
        if (a[2] && load(a[2], width)) {
            if (!sc_text(&alias, a[2], wide))
                return 0;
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
    case ApiOpenSCManagerA:
    case ApiOpenSCManagerW:
        if (a[0] || a[1])
            return error(50);
        m.op = ScManager;
        m.a = a[2];
        return rpc(&m);
    case ApiOpenServiceA:
    case ApiOpenServiceW:
        m.op = ScOpen;
        m.a = a[2];
        if (!sc_text(&m, a[1], id == ApiOpenServiceW))
            return 0;
        m.b = m.n;
        return rpc(&m);
    case ApiCreateServiceA:
    case ApiCreateServiceW:
        return create_service(a, id == ApiCreateServiceW);
    case ApiGetServiceDisplayNameA:
    case ApiGetServiceDisplayNameW:
        return sc_lookup_api(a, id == ApiGetServiceDisplayNameW, 0);
    case ApiGetServiceKeyNameA:
    case ApiGetServiceKeyNameW:
        return sc_lookup_api(a, id == ApiGetServiceKeyNameW, 1);
    case ApiEnumServicesStatusW:
    case ApiEnumServicesStatusA:
    case ApiEnumServicesStatusExW:
    case ApiEnumServicesStatusExA:
        return sc_enum_api(id, a);
    case ApiDeleteService:
        m.op = ScDelete;
        return rpc(&m);
    case ApiCloseServiceHandle:
        m.op = ScClose;
        return rpc(&m);
    case ApiStartServiceA:
    case ApiStartServiceW:
        if ((u32)a[1] || a[2])
            return error(50);
        m.op = ScStart;
        return rpc(&m);
    case ApiChangeServiceConfig2A:
    case ApiChangeServiceConfig2W: {
        if ((u32)a[1] != 1)
            return error(50);
        if (!a[2])
            return error(87);
        u64 text = load(a[2], 8);
        m.op = ScConfig;
        m.view = text ? ChangeDescription : KeepDescription;
        if (text &&
            !guest_text(&text, id == ApiChangeServiceConfig2W, m.data, 2 * (NameUnits - 1), &m.n)) {
            if (last_error == 206)
                return error(87);
            return 0;
        }
        return rpc(&m);
    }
    case ApiQueryServiceConfig2A:
    case ApiQueryServiceConfig2W: {
        int wide = id == ApiQueryServiceConfig2W;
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
        m.a = wide || sc_number_view(m.view) ? (u32)a[3] : FileBytes;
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
        return sc_string_reply(&m, 1, wide, a[2], a[3], a[4]);
    }
    case ApiQueryServiceConfigA:
    case ApiQueryServiceConfigW: {
        int wide = id == ApiQueryServiceConfigW;
        if (!a[3] || (!a[1] && (u32)a[2]))
            return error(87);
        access_at(a[3], 4, W);
        m.op = ScConfig;
        m.a = wide ? (u32)a[2] : FileBytes;
        if (!rpc(&m)) {
            if (m.error == 122)
                save(a[3], 4, m.b);
            return 0;
        }
        return sc_string_reply(&m, 0, wide, a[1], a[2], a[3]);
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
    case ApiStartServiceCtrlDispatcherA:
    case ApiStartServiceCtrlDispatcherW:
        return start_dispatcher(a[0], id == ApiStartServiceCtrlDispatcherW);
    case ApiRegisterServiceCtrlHandlerA:
    case ApiRegisterServiceCtrlHandlerW:
    case ApiRegisterServiceCtrlHandlerExA:
    case ApiRegisterServiceCtrlHandlerExW: {
        int basic = id == ApiRegisterServiceCtrlHandlerA || id == ApiRegisterServiceCtrlHandlerW;
        int wide = id == ApiRegisterServiceCtrlHandlerW || id == ApiRegisterServiceCtrlHandlerExW;
        if (!dispatcher.active || !a[1])
            return error(1063);
        access_at(a[1], arm ? 4 : 1, X);
        m.op = ScRegister;
        m.value = 0;
        if (!sc_text(&m, a[0], wide) || !rpc(&m))
            return 0;
        if (service_group.count) {
            if (m.value - GroupStatus >= service_group.count)
                fail("invalid shared service status handle", m.value);
            ServiceThread *s = &service_threads[m.value - GroupStatus];
            s->handler = a[1];
            s->basic = basic;
            s->context = basic ? 0 : a[2];
            return m.value;
        }
        dispatcher.handler = a[1];
        dispatcher.basic = basic;
        dispatcher.context = basic ? 0 : a[2];
        return m.value;
    }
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
