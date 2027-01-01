static struct {
    unsigned active, thread, stopped, wide, basic;
    u64 handler, context, return_pc;
} dispatcher;
#include "scstrings.h"
// The vector belongs to this new thread and stops below its TLS slots.
_Static_assert((ScArgCount + 2) * 8 + ScVectorBytes <= 0x3000 - 0x2400, "service arguments");
static void service_arguments(unsigned index, const Message *name, int wide) {
    unsigned count = name->view;
    if (!index || !count || count > ScArgCount + 1 || name->n > ScVectorBytes ||
        !sc_valid_vector(name->data, name->n, count))
        fail("invalid service arguments", name->n);
    u64 vector = TEB_AT(index) + 0x2400, strings = vector + 8 * (count + 1);
    const u8 *p = name->data;
    for (unsigned i = 0; i < count; ++i) {
        unsigned bytes = 2;
        while (little16(p + bytes - 2))
            bytes += 2;
        save(vector + 8 * i, 8, strings);
        u8 *dest = access_at(strings, bytes, W);
        if (wide) {
            memcpy(dest, p, bytes);
            strings += bytes;
        } else
            strings += ansi_bytes(p, bytes, dest);
        p += bytes;
    }
    save(vector + 8 * count, 8, 0);
    threads[index].second = vector;
}
static u64 start_service(const u64 *a, int wide) {
    unsigned count = a[1];
    if (count > ScArgCount || (count && !a[2]))
        return error(87);
    Message m = {.op = ScStart, .value = a[0], .a = count};
    if (count)
        access_at(a[2], 8 * count, R);
    for (unsigned i = 0; i < count; ++i) {
        u64 text = load(a[2] + 8 * i, 8);
        if (m.n > ScArgBytes - 2)
            return error(206);
        unsigned used;
        if (!guest_text(&text, wide, m.data + m.n, ScArgBytes - 2 - m.n, &used))
            return 0;
        m.n += used;
        encode(m.data + m.n, 2, 0);
        m.n += 2;
    }
    return rpc(&m);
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
    Message name = {.op = ScName, .view = 1, .n = ScVectorBytes};
    if (!rpc(&name))
        return 0;
    u64 args[] = {0, 0, load(table + 8, 8), name.view, 0, 0};
    u64 thread = create_thread(args);
    if (!thread)
        return 0;
    unsigned index = (thread - ThreadHandle) / 4;
    close_thread(thread);
    service_arguments(index, &name, wide);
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
    int session = sc_session_command(service_command);
    if (!dispatcher.handler || (session ? dispatcher.basic : !sc_control_right(service_command)))
        fail("unexpected service control", service_command);
    u32 result;
    if (session) {
        // WTSSESSION_NOTIFICATION lives in the dispatcher's guest stack
        // above the nested callback frame. Both fields are DWORDs.
        u64 notice = scratch_below(reg[arm ? 31 : 4], 8);
        if (!notice)
            fail("session notice stack", service_command);
        save(notice, 4, 8);
        save(notice + 4, 4, InteractiveSessionId);
        unsigned reason = service_command == ScViewerUp ? RemoteConnect : RemoteDisconnect;
        result =
            call_guest4(dispatcher.handler, ScSessionChange, reason, notice, dispatcher.context);
    } else
        result = service_invoke(dispatcher.handler, dispatcher.basic, service_command,
                                dispatcher.context);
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
    if ((u32)a[4] != service_type() || !sc_start_kind((u32)a[5]) ||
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
static u32 service_read_info(u32 info) {
    if (!info || (info & ~31u))
        return 87;
    if (info & 8) // SACL requires ACCESS_SYSTEM_SECURITY, never granted here.
        return 5;
    // Owner, group and integrity label are not provisioned.
    return info == 4 ? 0 : 50;
}
static u32 query_service_dacl(Message *m, u64 handle, u32 capacity) {
    *m = (Message){.op = ScConfig, .value = handle, .view = ReadServiceDacl, .a = capacity};
    if (!rpc(m))
        return m->error;
    if (m->n > capacity || m->n < ScRelativeHeader + 8 || m->n > ScRelativeHeader + ScAclBytes)
        fail("invalid service descriptor length", m->n);
    return 0;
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
    case ApiEnumDependentServicesW:
    case ApiEnumDependentServicesA:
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
        if (!rpc(&m))
            return 0;
        sc_drop_local(a[0]);
        return 1;
    case ApiNotifyServiceStatusChangeW:
    case ApiNotifyServiceStatusChangeA: {
        // A DWORD status is returned directly instead of a BOOL.
        u32 saved = last_error;
        u32 status = sc_request_notice(a[0], a[1], a[2], id == ApiNotifyServiceStatusChangeW);
        last_error = saved;
        return status;
    }
    case ApiStartServiceA:
    case ApiStartServiceW:
        return start_service(a, id == ApiStartServiceW);
    case ApiChangeServiceConfigA:
    case ApiChangeServiceConfigW: {
        // Only a start policy and a literal display name can change. Do
        // not even read pointers to fields outside the supported subset.
        for (unsigned i = 4; i <= 9; ++i)
            if (a[i])
                return error(50);
        m.op = ScConfig;
        m.view = ChangeSettings;
        m.a = a[2];
        m.b = a[1];
        m.c = a[3];
        if (a[10] && !sc_text(&m, a[10], id == ApiChangeServiceConfigW))
            return 0;
        return rpc(&m);
    }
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
    case ApiQueryServiceObjectSecurity: {
        u32 capacity = a[3];
        if (!a[4] || (!a[2] && capacity) || capacity > ScMaxDescriptor)
            return error(87);
        u32 status = service_read_info(a[1]);
        if (status)
            return error(status);
        access_at(a[4], 4, W);
        status = query_service_dacl(&m, a[0], capacity);
        if (status) {
            if (status == 122)
                save(a[4], 4, m.b);
            return error(status);
        }
        memcpy(access_at(a[2], m.n, W), m.data, m.n);
        save(a[4], 4, m.n);
        return 1;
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
    case ApiControlServiceExA:
    case ApiControlServiceExW: {
        if ((u32)a[2] != 1 || !a[3])
            return error(87);
        m.op = ScControl;
        m.a = a[1];
        m.view = 1;
        if (m.a == 1) {
            m.b = load(a[3], 4);
            if (!sc_reason_valid(m.b))
                return error(87);
            u64 comment = load(a[3] + 8, 8);
            if (comment &&
                !guest_text(&comment, id == ApiControlServiceExW, m.data, ScCommentBytes - 2, &m.n))
                return error(87);
            m.n += 2; // include the zero-initialized terminator
        }
        // ServiceStatus follows the reason, four padding bytes and the
        // Win64 comment pointer. Do not overwrite the final alignment gap.
        u8 *p = access_at(a[3] + 16, 36, W);
        int success = !!rpc(&m);
        if (success || (m.n && sc_control_status(m.error))) {
            if (m.n != 36)
                fail("extended service control status", m.n);
            memcpy(p, m.data, 36);
        }
        return success;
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
        if (!rpc(&m)) {
            if (id == ApiControlService && m.n == 28 && sc_control_status(m.error))
                memcpy(p, m.data, 28);
            return 0;
        }
        if (m.n != (extended ? 36u : 28u))
            fail("invalid service status length", m.n);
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
        if (!service_group.count)
            m.a = !basic;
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
