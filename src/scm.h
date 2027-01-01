// The launcher alone selects the service PE for the second worker. It
// runs only on an authorized start or an explicit automatic-start boot.
enum {
    ScBase = 0x70000,
    ServiceKernel = 1,
    ServiceOwn = 16,
    ServiceStopped = 1,
    ServiceStarting = 2,
    ServiceStopping = 3,
    ServiceRunning = 4,
    ServiceContinuing = 5,
    ServicePausing = 6,
    ServicePaused = 7,
    ScPauseAccess = 0x40,
    ScUserAccess = 0x100,
    ScAcceptStop = 1,
    ScAcceptPause = 2,
    ScAcceptParam = 8,
    ScAcceptSession = 0x80,
    ScSessionChange = 14,
    ScStatusHandle = 0x80000
};
#define CONTROL_WAIT 0xfffffffffffff001ul
static int service_mode, device_mode, network_services, system_services;
static void net_host_ack(unsigned failure);
static void net_host_disconnect(unsigned owner);
static unsigned service_type(void) {
    return device_mode ? ServiceKernel : ServiceOwn;
}
static unsigned driver_control(Message *m, int *defer);
static Name service_image, network_image;
typedef struct {
    unsigned access, kind, owner;
} ScHandle;
typedef struct {
    ScHandle handles[OpenCount];
    u32 tags[OpenCount];
    unsigned count, refs;
    Name name;
    unsigned installed, deleted, released, connected, registered, extended, control, issued;
    u32 status[7];
    u64 deadline;
} ScManagerState;
static ScManagerState scm, installing;
static void install_disconnect(unsigned owner);
static int job_worker(unsigned owner) {
    return (start_installed || boot_network) && owner == 2;
}
static void configure_service(const char *name) {
    Message m = {0};
    for (unsigned i = 0; name[i]; i++) {
        if (i >= NameUnits - 1 || (u8)name[i] >= 128)
            fail("need an ASCII service name", i);
        m.data[i * 2] = name[i];
        m.n += 2;
    }
    if (!parse_name(&scm.name, &m, 0))
        fail("invalid service name", 0);
    scm.installed = 1;
    scm.status[0] = service_type();
    scm.status[1] = ServiceStopped;
}
static void service_filename(Name *target, const char *path) {
    const char *base = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            base = p + 1;
    Message alias = {0};
    for (unsigned i = 0; base[i]; i++) {
        if (i >= NameUnits - 1 || (u8)base[i] >= 128)
            fail("need an ASCII service image name", i);
        alias.data[i * 2] = base[i];
        alias.n += 2;
    }
    if (!parse_name(target, &alias, 1))
        fail("invalid service image name", 0);
}
static void select_service(const char *path) {
    service_filename(&service_image, path);
}
static ScHandle *sc_handle(unsigned owner, u64 value) {
    unsigned i = number_index(value, ScBase, ServiceTags);
    if (i >= scm.count || tagged_number(i, ScBase, scm.tags) != value)
        return 0;
    ScHandle *h = &scm.handles[i];
    return h->kind && h->owner == owner ? h : 0;
}
static unsigned sc_slot(void) {
    if (scm.count < OpenCount)
        return scm.count;
    for (unsigned i = 0; i < OpenCount; i++)
        if (!scm.handles[i].kind && can_reuse(scm.tags[i], ServiceTags))
            return i;
    return OpenCount;
}
static u64 sc_assign(unsigned owner, unsigned i, unsigned kind, unsigned access) {
    scm.handles[i] = (ScHandle){access, kind, owner};
    if (kind == 2)
        scm.refs++;
    return issue_number(i, ScBase, ServiceTags, &scm.count, scm.tags);
}
static int persistent_service, boot_service, install_service, install_application;
// The machine installer can commit a product without having SCM authority.
// Only the operator selects the profile, never the guest package.
static int machine_install(void) {
    return install_service || install_application;
}
static void sc_catalog_event(unsigned slot, unsigned change);
static void sc_retire(void) {
    if (!scm.refs && scm.deleted && scm.status[1] == ServiceStopped) {
        sc_catalog_event(1, ScDeleted);
        scm.installed = scm.deleted = 0;
        if (persistent_service) {
            memset(&saved_service, 0, sizeof(saved_service));
            state_dirty = 1;
            state_save();
        }
    }
}
// The process ID stays valid during both pause transitions.
static int sc_has_process(u32 state) {
    return state >= ServiceRunning && state <= ServicePaused;
}
static void sc_write_status(Message *m, unsigned bytes, const u32 status[7]) {
    for (unsigned i = 0; i < 7; i++)
        encode(m->data + 4 * i, 4, status[i]);
    if (bytes == 36) {
        encode(m->data + 28, 4, !device_mode && sc_has_process(status[1]) ? guest_pid(1) : 0);
        encode(m->data + 32, 4, 0);
    }
    m->n = bytes;
}
// Keep control delivery separate from state changes. Only a registered
// ServiceMain or handler can publish the next state via SetServiceStatus.
static unsigned sc_report_status(u32 status[7], Message *m, unsigned type, int interactive) {
    u32 next[7];
    for (unsigned i = 0; i < 7; i++)
        next[i] = decode(m->data + 4 * i, 4);
    unsigned before = status[1], after = next[1];
    unsigned supported = ScAcceptStop | (interactive ? ScAcceptPause | ScAcceptParam : 0);
    if (status == scm.status && type == ServiceOwn && boot_service && workspace &&
        service_client_package[0] && scm.extended)
        supported |= ScAcceptSession;
    if (next[0] != type || after < ServiceStopped ||
        after > (interactive ? ServicePaused : ServiceRunning) || (next[2] & ~supported) ||
        (after == ServiceStarting && before != ServiceStarting) ||
        (after > ServiceRunning && !sc_has_process(before)) ||
        (sc_has_process(after) && before == ServiceStopping) || (!sc_has_process(after) && next[2]))
        return 87;
    memcpy(status, next, sizeof next);
    m->value = 1;
    return 0;
}
#include "screason.h"
static int sc_control_status(unsigned result) {
    return !result || result == 1052 || result == 1061 || result == 1062;
}
// Keep StartEntry and the upper bits used for shared-service routing
// strictly internal. ControlService passes an entire DWORD.
static unsigned sc_control_right(u32 code) {
    switch (code) {
    case 1:
        return 0x20;
    case 2:
    case 3:
    case 6:
        return ScPauseAccess;
    case 4:
        return 0x80;
    default:
        return code >= 128 && code <= 255 ? ScUserAccess : 0;
    }
}
static unsigned sc_check_control(const ScHandle *h, Message *m, unsigned n, const u32 status[7],
                                 int registered) {
    u32 code = m->a;
    if (m->view) {
        if (m->view != 1 || m->c)
            return 87;
        if (code == 1) {
            if (!sc_reason_valid(m->b) || n > ScCommentBytes || !log_strings(m->data, n, 1))
                return 87;
            m->c = n; // keep the checked length until the handler responds
        } else if (n || m->b)
            return 87;
    } else if (n != 28)
        return 1052;
    unsigned right = sc_control_right(code);
    if (!right) {
        if (m->view)
            return 87;
        if (h->access & 4)
            sc_write_status(m, 28, status);
        return 1052;
    }
    if (!(h->access & right))
        return 5;
    unsigned accepted = 0;
    if (code == 1)
        accepted = ScAcceptStop;
    else if (code == 2 || code == 3)
        accepted = ScAcceptPause;
    else if (code == 6)
        accepted = ScAcceptParam;
    unsigned result = 0;
    if (status[1] == ServiceStopped)
        result = 1062;
    else if (!sc_has_process(status[1]) || !registered)
        result = 1061;
    else if (accepted && !(status[2] & accepted))
        result = 1052;
    // On these failures the caller still observes the service's status.
    if (result)
        sc_write_status(m, sc_control_bytes(m), status);
    return result;
}
static void sc_complete(unsigned failure);
#include "scargs.h"
#include "scgroup.h"
#include "scconfig.h"
#include "scnames.h"
#include "scwatch.h"
#include "scboot.h"
static void sc_status(Message *m, unsigned bytes) {
    const u32 *status = service_group.count ? service_group.entries[service_group.selected].status : scm.status;
    sc_write_status(m, bytes, status);
}
static int sc_idle(void) {
    return service_group.count ? group_idle() : scm.status[1] == ServiceStopped;
}
static void sc_complete(unsigned failure) {
    sc_clear_arguments();
    if (boot_service) {
        if (failure || (boot_phase != BootStarting && boot_phase != BootStopping))
            fail("automatic service response", failure);
        return;
    }
    if (network_services) {
        net_host_ack(failure);
        return;
    }
    Channel *c = &channels[0];
    if (!c->pid || (c->pending.op != ScStart && c->pending.op != ScControl))
        fail("orphan service response", failure);
    Message *reply = &c->pending;
    if (!failure && reply->op == ScControl && reply->view && reply->a == 1) {
        const Name *name =
            service_group.count ? &service_group.entries[service_group.selected].name : &scm.name;
        failure = sc_log_reason(reply, name);
    }
    if (failure)
        reply->error = failure;
    if (reply->op == ScControl && sc_control_status(failure))
        sc_status(reply, sc_control_bytes(reply));
    reply->value = !failure;
    respond(c);
    scm.deadline = 0;
}
static unsigned own_worker(ScManagerState *server, Message *m, unsigned n) {
    if (!server->released || (server->status[1] == ServiceStopped && m->op != ScAcknowledge))
        return 1063;
    if (m->op == ScName) {
        if (m->view && (server->connected || server->status[1] != ServiceStarting))
            return 1063;
        if (server == &installing) {
            unsigned status = sc_reply_vector(m, n, &server->name, installed_args);
            if (!status && m->view)
                installed_args = (ScArgView){0};
            return status;
        }
        return sc_name_reply(m, n, &server->name, server == &scm);
    }
    if (m->op == ScDispatch) {
        if (server->connected)
            return 1056;
        server->connected = 1;
        if (server == &scm)
            sc_complete(0);
        m->value = 1;
        return 0;
    }
    if (!server->connected)
        return 1063;
    if (m->op == ScRegister) {
        Name name = {0};
        Message nm = {.n = n};
        memcpy(nm.data, m->data, n);
        if (!parse_name(&name, &nm, 0) || !name_equal_folded(&name, &server->name))
            return 1083;
        if (server->registered)
            return 1056;
        if (m->a > 1)
            return 87;
        server->extended = m->a;
        server->registered = 1;
        m->value = ScStatusHandle;
        return 0;
    }
    if (!server->registered)
        return 6;
    if (m->op == ScAcknowledge) {
        if (!server->issued || !server->control)
            return 87;
        if (server == &scm && sc_session_command(server->control)) {
            if (n || m->b || m->c || m->value)
                return 87;
            return sc_session_reply(m);
        }
        server->control = server->issued = 0;
        if (server == &scm)
            sc_complete(m->a);
        else if (m->a)
            fail("installed service rejected stop", m->a);
        m->value = 1;
        return 0;
    }
    if (m->op != ScReport || n != 28 || m->value != ScStatusHandle)
        return 6;
    unsigned err = sc_report_status(server->status, m, ServiceOwn, server == &scm && !boot_service);
    if (!err && server == &scm)
        sc_retire();
    return err;
}
static unsigned service_worker(unsigned owner, Message *m, unsigned n) {
    return service_group.count ? group_worker(owner, m, n) : own_worker(&scm, m, n);
}
static unsigned service_controller(unsigned owner, Message *m, unsigned n, int *defer) {
    // Ordinary applications see the session's SCM, never the host. The
    // launcher alone can reserve a worker and authorize registration.
    if (!service_mode || boot_service) {
        if (m->op >= ScName && m->op <= ScAcknowledge)
            return 1063;
        if (m->op == ScManager && (m->a & ~(1u | ScEnumerateAccess)))
            return 5;
    }
    if (m->op == ScManager) {
        if (m->a & ~(ScEnumerateAccess | (service_group.count ? 1u : 3u)))
            return 5;
        unsigned slot = sc_slot();
        if (slot == OpenCount)
            return 4;
        m->value = sc_assign(owner, slot, 1, m->a | 1);
        return 0;
    }
    if (m->op == ScReceive)
        return sc_receive(owner, m, n);
    ScHandle *h = sc_handle(owner, m->value);
    if (!h)
        return 6;
    if (m->op == ScWatch || m->op == ScUnwatch)
        return sc_subscribe(h, m, n);
    if (m->op == ScClose) {
        sc_forget(m->value);
        if (h->kind == 2)
            scm.refs--;
        h->kind = 0;
        sc_retire();
        m->value = 1;
        return 0;
    }
    if (m->op == ScEnumerate)
        return service_enumerate(h, m, n);
    if (m->op == ScLookup)
        return service_name_lookup(h, m, n);
    if (m->op == ScOpen || m->op == ScCreate) {
        if (h->kind != 1)
            return 6;
        if (m->op == ScCreate && (!service_mode || !(h->access & 2)))
            return 5;
        unsigned allowed = boot_service ? 5u : 0x100b5u;
        if (!owner && !device_mode)
            allowed |= ScDependentAccess;
        if (!owner && service_mode && !boot_service && !device_mode && !network_services)
            allowed |= ScPauseAccess | ScUserAccess;
        if (!owner && service_mode && !service_group.count && !boot_service && !device_mode)
            allowed |= ScChangeAccess;
        // Permit a control reader only on a service with a real DACL.
        // Its name and the access check below must select the same record.
        if (!owner && !device_mode && m->op == ScOpen)
            allowed |= ScReadControl;
        if (m->a & ~allowed)
            return 5;
        unsigned slot = sc_slot();
        if (slot == OpenCount)
            return 4;
        if (!m->b || m->b > n || (m->op == ScOpen && m->b != n))
            return 87;
        Name name = {0};
        Message nm = {.n = m->b};
        memcpy(nm.data, m->data, m->b);
        if (!parse_name(&name, &nm, 0))
            return 123;
        int stored = m->op == ScOpen && sc_readonly(&name);
        if ((m->a & ScReadControl) &&
            !(stored ? saved_service.protection.dacl
                     : (!service_group.count && scm.installed &&
                        name_equal_folded(&name, &scm.name) && live_config.protection.dacl)))
            return 5;
        if (stored) {
            if (owner && system_services)
                return 1060;
            if (!sc_permits(&saved_service.protection, owner, m->a) ||
                (m->a & ~(ScQueryAccess | ScQueryStatus | ScDependentAccess | ScReadControl)))
                return 5;
            m->value = sc_assign(owner, slot, ScStored, m->a);
            return 0;
        }
        if (service_group.count)
            return m->op == ScOpen ? group_open(owner, slot, &name, m) : 5;
        if (m->op == ScCreate) {
            if (m->c != service_type())
                return 50;
            if (scm.installed)
                return scm.deleted ? 1072 : 1073;
            if (scm.released)
                return 50;
            unsigned configuration = sc_create_config(m,n,&name);
            if (configuration)
                return configuration;
            scm.installed = 1;
            scm.name = name;
            memset(scm.status, 0, sizeof scm.status);
            scm.status[0] = service_type();
            scm.status[1] = ServiceStopped;
            sc_catalog_event(1, ScCreated);
        } else if (!scm.installed || !name_equal_folded(&name, &scm.name))
            return 1060;
        else if (scm.deleted)
            return 1072;
        if (m->op == ScOpen && !sc_permits(&live_config.protection, owner, m->a))
            return 5;
        m->value = sc_assign(owner, slot, 2, m->a);
        return 0;
    }
    if (m->op == ScConfig)
        return m->view ? sc_extra(h, m, n) : sc_config_reply(h, m, n);
    if (h->kind == ScStored)
        return sc_saved_status(h, m, n);
    if (service_group.count && h->kind >= GroupHandle)
        return group_action(h, m, n, defer);
    if (h->kind != 2)
        return 6;
    if (m->op == ScQuery) {
        if (!(h->access & 4))
            return 5;
        if (n != 28 && n != 36)
            return 87;
        sc_status(m, n);
        m->value = 1;
        return 0;
    }
    if (m->op == ScDelete) {
        if (!(h->access & 0x10000))
            return 5;
        if (scm.deleted)
            return 1072;
        scm.deleted = 1;
        m->value = 1;
        return 0;
    }
    if (m->op == ScStart) {
        if (!(h->access & 16))
            return 5;
        if (scm.deleted)
            return 1072;
        if (scm.status[1] != ServiceStopped)
            return 1056;
        if (!device_mode && live_config.start == 4)
            return 1058;
        if (scm.released)
            return 50;
        unsigned err = sc_start_parameters(m, n);
        if (err)
            return err;
        if (device_mode)
            return driver_control(m, defer);
        scm.status[1] = ServiceStarting;
        scm.status[6] = 2000;
        scm.released = 1;
        if (!exact(Write, channels[1].reply[1], "!", 1))
            fail("service handshake", 0);
    } else if (m->op == ScControl) {
        unsigned failure = sc_check_control(h, m, n, scm.status, scm.registered);
        if (failure)
            return failure;
        if (device_mode)
            return driver_control(m, defer);
        scm.control = m->a;
    } else
        return 5;
    scm.deadline = monotonic() + 30000000000ul;
    *defer = 1;
    return 0;
}
// A service running an installer action has no controller channel. Allow
// only read-only queries about this session's shared service group during
// the claimed request. Do not delegate service control to the worker.
static int installer_owner(unsigned owner, unsigned request);
#include "installcatalog.h"
static unsigned check_installer_query(unsigned owner, Message *m, unsigned n) {
    if (!installer_owner(owner, m->c) || !network_services || service_group.count != SharedServices)
        return 5;
    if (install_catalog)
        return catalog_request(m, n);
    switch (m->op) {
    case ScManager:
        if (m->a & ~1u || n)
            return 5;
        break;
    case ScOpen:
        if (m->a != ScQueryStatus)
            return 5;
        break;
    case ScQuery:
        if (m->a)
            return 5;
        break;
    case ScClose:
        if (n)
            return 5;
        break;
    default:
        return 5;
    }
    int defer = 0;
    unsigned status = service_controller(owner, m, n, &defer);
    if (defer)
        fail("deferred installer status query", m->op);
    return status;
}
// At most one policy diagnostic per session, with a denial taking
// precedence over an inactive dependency. No names, masks or guest data.
static int installer_in_progress(unsigned owner);
enum InstallerQueryError {
    QueryOK, QueryScope, QueryUnknown, QueryInvalid, QueryManagerAccess, QueryServiceAccess,
    QueryOperationAccess, QueryUnsupported
};
static enum InstallerQueryError installer_refusal;
static int inactive_dependency;
static unsigned installer_query(unsigned owner, Message *m, unsigned n) {
    unsigned status = check_installer_query(owner, m, n);
    if (!network_services || !installer_in_progress(owner))
        return status;
    // A required-length probe is part of a successful Win32 query.
    if (status && !installer_refusal && !(m->op == ScConfig && status == 122)) {
        if (!installer_owner(owner, m->c))
            installer_refusal = QueryScope;
        else if (status == 50 && m->op == ScConfig)
            installer_refusal = QueryUnsupported;
        else if (status != 5)
            installer_refusal = status == 1060 ? QueryUnknown : QueryInvalid;
        else if (m->op == ScManager)
            installer_refusal = QueryManagerAccess;
        else if (m->op == ScOpen)
            installer_refusal = QueryServiceAccess;
        else
            installer_refusal = QueryOperationAccess;
    }
    if (!status && m->op == ScQuery && decode(m->data + 4, 4) != ServiceRunning)
        inactive_dependency = 1;
    return status;
}
static void release_installer_handles(void) {
    for (unsigned i = 0; i < scm.count; i++)
        if (scm.handles[i].owner == 1)
            scm.handles[i].kind = 0;
}
static void service_request(unsigned owner, Channel *channel) {
    Message *m = &channel->pending;
    unsigned n = m->n;
    m->n = 0;
    int defer = 0;
    unsigned err;
    if (owner && (m->op == ScWatch || m->op == ScUnwatch || m->op == ScReceive))
        err = 5;
    else if (service_mode && owner && (m->op == ScLookup || m->op == ScEnumerate))
        err = 5; // no extra authority for an installer or service worker
    else if (job_worker(owner))
        err = own_worker(&installing, m, n);
    else if (service_mode && owner) {
        if (system_services && (m->op < ScName || m->op == ScConfig))
            err = installer_query(owner, m, n);
        else
            err = service_worker(owner, m, n);
    } else
        err = service_controller(owner, m, n, &defer);
    if (err) {
        m->value = 0;
        m->error = err;
    }
    if (!err && sc_tracked)
        sc_capture();
    if (!defer)
        respond(channel);
}
static void service_disconnect(unsigned i) {
    if (!i)
        while (sc_tracked)
            sc_untrack(__builtin_ctz(sc_tracked));
    if ((start_installed || boot_network) && (!i || job_worker(i))) {
        install_disconnect(i);
        return;
    }
    if (boot_service) {
        sc_boot_exit(i);
        return;
    }
    if (network_services) {
        if (system_services && i == 1)
            release_installer_handles();
        net_host_disconnect(i);
        return;
    }
    if (!service_mode) {
        for (unsigned j = 0; j < scm.count; ++j)
            if (scm.handles[j].owner == i)
                scm.handles[j].kind = 0;
        return;
    }
    if (device_mode && scm.released)
        return; // The device worker has its own cleanup and unload protocol.
    if (!i) {
        if (persistent_service) {
            for (unsigned j=0;j<scm.count;j++) {
                ScHandle *h=scm.handles+j;
                if (!h->owner && h->kind==2) {
                    h->kind=0;
                    scm.refs--;
                }
            }
            sc_retire();
        }
        if (!scm.released) {
            if (!exact(Write, channels[1].reply[1], "-", 1))
                fail("cancel unused service worker", 0);
        } else if (!sc_idle() && channels[1].pid)
            fail("controller exited with active service", scm.status[1]);
    } else if (service_group.count) {
        group_exit();
    } else if (scm.released && scm.status[1] != ServiceStopped) {
        scm.status[1] = ServiceStopped;
        scm.status[2] = 0;
        scm.status[3] = 1067;
        if (scm.deadline)
            sc_complete(1067);
    }
}
