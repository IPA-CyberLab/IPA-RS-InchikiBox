#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 value) {
    say(s);
    hex(value);
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 251);                                                              \
    } while (0)
static unsigned request_as(unsigned owner, Message *m) {
    int pending = 0;
    unsigned n = m->n;
    m->n = 0;
    unsigned status = service_controller(owner, m, n, &pending);
    CHECK(!pending);
    return status;
}
static unsigned issue(Message *m) {
    return request_as(0, m);
}
static Message make(u64 manager, const u16 *alias, unsigned access) {
    Message m = {.op = ScCreate, .value = manager, .a = access, .b = 4, .c = ServiceOwn, .n = 4};
    memcpy(m.data, u"試験", 4);
    while (*alias) {
        encode(m.data + m.n, 2, *alias++);
        m.n += 2;
    }
    return m;
}
static void repeated(u64 manager, u64 original) {
    // Leave open service and manager handles in place during reuse.
    u64 old = 0;
    for (unsigned i = 0; i < 512; i++) {
        Message m = make(manager, u"", 4);
        m.op = ScOpen;
        CHECK(!issue(&m) && scm.refs == 2);
        u64 handle = m.value;
        CHECK(handle != original && handle != old && !sc_handle(0, old));
        CHECK(!sc_handle(0, (1ul << 32) | handle) && !sc_handle(0, handle + 1) &&
              !sc_handle(0, KeyTags));
        if (i >= OpenCount)
            CHECK(handle >= ServiceTags);
        m = (Message){.op = ScClose, .value = old};
        CHECK(issue(&m) == 6 && scm.refs == 2);
        m = (Message){.op = ScDelete, .value = handle};
        CHECK(issue(&m) == 5 && !scm.deleted);
        m = (Message){.op = ScClose, .value = handle};
        CHECK(!issue(&m) && !sc_handle(0, handle) && scm.refs == 1);
        old = handle;
    }
    u64 extra[OpenCount - 3];
    for (unsigned i = 0; i < OpenCount - 3; i++) {
        Message m = {.op = ScManager, .a = 1};
        CHECK(!issue(&m));
        extra[i] = m.value;
    }
    Message m = {.op = ScManager, .a = 1};
    CHECK(issue(&m) == 4);
    m = make(manager, u"", 4);
    m.op = ScOpen;
    CHECK(issue(&m) == 4 && scm.refs == 1);
    for (unsigned i = 0; i < OpenCount - 3; i++) {
        m = (Message){.op = ScClose, .value = extra[i]};
        CHECK(!issue(&m));
    }
}
static Message label_request(u64 manager, int reverse, const u16 *text) {
    Message m = {.op = ScLookup, .value = manager, .a = reverse};
    while (*text) {
        encode(m.data + m.n, 2, *text++);
        m.n += 2;
    }
    return m;
}
static int label_reply(const Message *m, const u16 *text) {
    unsigned i = 0;
    while (text[i]) {
        if (2 * i + 2 > m->n || decode(m->data + 2 * i, 2) != text[i])
            return 0;
        i++;
    }
    return m->value == 1 && m->n == 2 * i;
}
static void labels(void) {
    Message m = {.op = ScManager, .a = 1};
    CHECK(!issue(&m));
    u64 manager = m.value;
    saved_service = (ScRecord){.name.ch = u"Demo", .display.ch = u"日本語 Job"};
    m = label_request(manager, 0, u"DEMO");
    CHECK(request_as(1, &m) == 6 && !m.n);
    m = label_request(manager, 0, u"DEMO");
    CHECK(!issue(&m) && label_reply(&m, u"日本語 Job"));
    m = label_request(manager, 1, u"日本語 job");
    CHECK(!issue(&m) && label_reply(&m, u"Demo"));
    m = label_request(manager, 0, u"Demo");
    m.n--;
    CHECK(issue(&m) == 87 && !m.n);
    m = label_request(manager, 2, u"Demo");
    CHECK(issue(&m) == 87);
    m = label_request(manager, 0, u"Demo");
    m.c = 1;
    CHECK(issue(&m) == 87);
    m = label_request(manager, 0, u"Demo");
    m.n = NameUnits * 2;
    CHECK(issue(&m) == 87);
    m = label_request(manager, 0, u"x\\y");
    CHECK(issue(&m) == 123);
    m = label_request(manager, 1, u"Demo");
    CHECK(issue(&m) == 1060);
    saved_service.protection = (ScProtection){.dacl = 8, .data = {2, 0, 8, 0}};
    m = label_request(manager, 0, u"Demo");
    CHECK(issue(&m) == 5 && !m.n);
    m = label_request(manager, 1, u"日本語 Job");
    CHECK(issue(&m) == 5 && !m.n);
    saved_service = (ScRecord){0};
    m = (Message){.op = ScClose, .value = manager};
    CHECK(!issue(&m));
    m = label_request(manager, 0, u"Demo");
    CHECK(issue(&m) == 6);
    memset(&scm, 0, sizeof scm);
}
static Message listing(u64 manager) {
    return (Message){.op = ScEnumerate, .value = manager, .a = 0x3b, .b = 3};
}
static void enumeration(void) {
    Message m = {.op = ScManager, .a = 4};
    CHECK(!issue(&m));
    u64 reader = m.value;
    m = make(reader, u"job.exe", 4);
    CHECK(issue(&m) == 5);
    m = listing(reader);
    CHECK(!issue(&m) && !m.n && m.value);
    saved_service = (ScRecord){.name.ch = u"Stored", .display.ch = u"日本語 Job"};
    m = listing(reader);
    CHECK(request_as(1, &m) == 6 && !m.n);
    m = listing(reader);
    m.n = 2;
    CHECK(issue(&m) == 87 && !m.n);
    m = listing(reader);
    m.c = SharedServices + 3;
    CHECK(issue(&m) == 87 && !m.n);
    m = listing(reader);
    CHECK(!issue(&m) && m.n == ScEnumBytes && decode(m.data + 8, 4) == ServiceStopped);
    CHECK(decode(m.data + 32, 4) == 0 && decode(m.data + 40, 2) == 'S');
    saved_service.protection = (ScProtection){.dacl = 8, .data = {2, 0, 8, 0}};
    m = listing(reader);
    CHECK(!issue(&m) && !m.n);
    configure_group("One,Two");
    SharedService *one = &service_group.entries[0];
    one->status[1] = ServiceRunning;
    m = listing(reader);
    CHECK(!issue(&m) && m.n == 2 * ScEnumBytes && decode(m.data + 40, 2) == 'O');
    CHECK(decode(m.data + 32, 4) == guest_pid(1));
    unsigned next = decode(m.data + ScEnumBytes, 4);
    m = listing(reader);
    m.c = next;
    CHECK(!issue(&m) && m.n == ScEnumBytes && decode(m.data + 40, 2) == 'T');
    m = listing(reader);
    m.b = 2;
    CHECK(!issue(&m) && m.n == ScEnumBytes && decode(m.data + 40, 2) == 'T');
    m = listing(reader);
    m.b = 1;
    CHECK(!issue(&m) && m.n == ScEnumBytes && decode(m.data + 40, 2) == 'O');
    // The controller may enumerate dependents but the stored job can
    // still deny status access. Its name must then be absent from replies.
    static const u16 required[] = u"oNe\0";
    CHECK(!decode_dependencies(&saved_service, (const u8 *)required, sizeof required));
    m = (Message){.op = ScOpen, .value = reader, .a = ScDependentAccess, .b = 6, .n = 6};
    memcpy(m.data, u"ONE", 6);
    CHECK(!issue(&m));
    u64 root = m.value;
    Message depend = {.op = ScEnumerate, .b = 3, .view = ScDependentView, .value = root};
    m = depend;
    CHECK(!issue(&m) && !m.n && m.value);
    saved_service.protection = (ScProtection){0};
    m = depend;
    CHECK(!issue(&m) && m.n == ScEnumBytes && decode(m.data + 40, 2) == 'S');
    m = depend;
    m.b = 1;
    CHECK(!issue(&m) && !m.n);
    m = depend;
    m.c = 1;
    CHECK(issue(&m) == 87 && !m.n);
    m = depend;
    m.a = 16;
    CHECK(issue(&m) == 87 && !m.n);
    m = depend;
    CHECK(request_as(1, &m) == 6 && !m.n);
    m = (Message){.op = ScOpen, .value = reader, .a = ScDependentAccess, .b = 6, .n = 6};
    memcpy(m.data, u"two", 6);
    CHECK(!issue(&m));
    depend.value = m.value;
    m = depend;
    CHECK(!issue(&m) && !m.n);
    Name root_name = {u"One"};
    saved_service.dependency_units = NameUnits + 1;
    CHECK(!sc_requires_name(&saved_service, &root_name));
    saved_service.dependency_units = 4;
    CHECK(!sc_requires_name(&saved_service, &root_name));
    memset(&service_group, 0, sizeof service_group);
    saved_service = (ScRecord){0};
    service_disconnect(0);
    m = listing(reader);
    CHECK(issue(&m) == 6 && !m.n);
    memset(&scm, 0, sizeof scm);
}
static void arguments(void) {
    Name name = {.ch = u"Job"};
    Message input = {.op = ScStart, .a = 2, .data = {'q', 0, 0, 0, 0, 0}};
    CHECK(sc_start_parameters(&input, 5) == 87);
    CHECK(sc_start_parameters(&input, 4) == 87);
    input.a = 1;
    CHECK(sc_start_parameters(&input, 2) == 87);
    input.a = 2;
    CHECK(sc_start_parameters(&input, ScArgBytes + 2) == 87);
    CHECK(!sc_launch.count && !sc_start_parameters(&input, 6));
    input.data[0] = 'z';
    CHECK(sc_start_parameters(&input, 6) == 1061 && sc_launch.count == 2);
    Message output = {.op = ScName, .view = 1};
    CHECK(sc_name_reply(&output, 12, &name, 1) == 122 && !output.n && sc_launch.count == 2);
    CHECK(!sc_name_reply(&output, 16, &name, 0) && output.n == 8 && output.view == 1);
    CHECK(!sc_name_reply(&output, 16, &name, 1) && output.n == 14 && output.view == 3);
    CHECK(sc_valid_vector(output.data, output.n, output.view) && output.data[8] == 'q');
    CHECK(!sc_launch.count && !sc_launch.bytes && !sc_launch.data[0]);
    // The first request for the next service sees only its own name.
    output = (Message){.op = ScName, .view = 1};
    CHECK(!sc_name_reply(&output, 16, &name, 1) && output.n == 8 && output.view == 1);
    device_mode = 1;
    CHECK(!sc_start_parameters(&input, 6) && !sc_launch.count);
    device_mode = 0;
}
static void ordinary(void) {
    Message m = {.op = ScManager, .a = 3};
    CHECK(request_as(1, &m) == 5);
    m = (Message){.op = ScManager, .a = 1};
    CHECK(!issue(&m));
    u64 mine = m.value;
    m = (Message){.op = ScManager, .a = 1};
    CHECK(!request_as(1, &m));
    u64 theirs = m.value;
    m = make(mine, u"selected.exe", 4);
    CHECK(issue(&m) == 5 && !scm.installed);
    m = make(mine, u"", 4);
    m.op = ScOpen;
    CHECK(request_as(1, &m) == 6);
    m = make(mine, u"", 4);
    m.op = ScOpen;
    CHECK(issue(&m) == 1060);
    m = (Message){.op = ScClose, .value = theirs};
    CHECK(issue(&m) == 6);
    m = (Message){.op = ScDispatch};
    CHECK(request_as(1, &m) == 1063 && !scm.connected);
    service_disconnect(1);
    CHECK(sc_handle(0, mine) && !sc_handle(1, theirs));
    service_disconnect(0);
    CHECK(!sc_handle(0, mine));
    memset(&scm, 0, sizeof scm);
}
// Both worker paths use the same validation. Check rejected reports
// before and after stop without changing the last published status.
static void stop_reasons(void) {
    u32 status[7] = {ServiceOwn, ServiceRunning, ScAcceptStop};
    ScHandle h = {.kind = 2, .access = 32};
    Message q = {.op = ScControl, .a = 1, .view = 1, .b = 0x40050014};
    CHECK(sc_reason_valid(0x10060017) && sc_reason_valid(0x20ffffff) &&
          sc_reason_valid(0x20400100));
    CHECK(!sc_reason_valid(0x204000ff) && !sc_reason_valid(0x60010001) &&
          !sc_reason_valid(0x40010018));
    // Forged lengths, extra strings and malformed UTF-16 are all rejected
    // before the worker or the System log can observe a request.
    const unsigned bad[] = {0, 1, 3, 4, ScCommentBytes + 2, ~0u};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++)
        CHECK(sc_check_control(&h, &q, bad[i], status, 1) == 87 && !q.c && !q.n);
    encode(q.data, 2, 0xd800);
    CHECK(sc_check_control(&h, &q, 4, status, 1) == 87 && !q.c);
    encode(q.data, 2, 0);
    q.view = 2;
    CHECK(sc_check_control(&h, &q, 2, status, 1) == 87 && !q.c);
    q.view = 1;
    q.c = 2;
    CHECK(sc_check_control(&h, &q, 2, status, 1) == 87);
    q.c = 0;
    q.a = 4;
    CHECK(sc_check_control(&h, &q, 0, status, 1) == 87);
    q.a = 1;
    memset(q.data, 0x44, ScCommentBytes);
    CHECK(sc_check_control(&h, &q, ScCommentBytes, status, 1) == 87);
    encode(q.data + ScCommentBytes - 2, 2, 0);
    CHECK(!sc_check_control(&h, &q, ScCommentBytes, status, 1) && q.c == ScCommentBytes && !q.n &&
          !system_events.count && status[1] == ServiceRunning);
    Name name = {u"S0"};
    CHECK(!sc_log_reason(&q, &name) && system_events.count == 1);
    u8 *event = system_events.entries[0];
    unsigned data = decode(event + 52, 4);
    CHECK(data == decode(event + 36, 4) + sizeof u"S0" + ScCommentBytes && data <= FileBytes - 8 &&
          decode(event + data, 4) == 0x40050014);
    q.c++;
    CHECK(sc_log_reason(&q, &name) == 87 && system_events.count == 1);
    system_events = (EventLog){0};
}
static void pause_controls(void) {
    u32 status[7] = {ServiceOwn, ServiceStarting};
    ScHandle toggle = {.kind = 2, .access = ScPauseAccess};
    Message report = {.op = ScReport}, query = {.op = ScControl, .a = 2};
    encode(report.data, 4, ServiceOwn);
    encode(report.data + 4, 4, ServicePaused);
    CHECK(sc_report_status(status, &report, ServiceOwn, 1) == 87 && status[1] == ServiceStarting);
    CHECK(sc_check_control(&toggle, &query, 28, status, 1) == 1061 && query.n == 28 &&
          decode(query.data + 4, 4) == ServiceStarting);
    encode(report.data + 4, 4, ServiceRunning);
    encode(report.data + 8, 4, ScAcceptPause);
    CHECK(sc_report_status(status, &report, ServiceOwn, 0) == 87 && status[1] == ServiceStarting);
    CHECK(!sc_report_status(status, &report, ServiceOwn, 1));
    query.n = 0;
    CHECK(sc_check_control(&toggle, &query, 27, status, 1) == 1052 && !query.n);
    CHECK(!sc_check_control(&toggle, &query, 28, status, 1) && !query.n);
    query.a = 1;
    CHECK(sc_check_control(&toggle, &query, 28, status, 1) == 5 && !query.n);
    query.a = 4;
    CHECK(sc_check_control(&toggle, &query, 28, status, 1) == 5 && !query.n);
    for (unsigned code = 0; code < 512; code++) {
        unsigned required = code == 1                             ? 32
                            : code == 4                           ? 128
                            : code == 2 || code == 3 || code == 6 ? 64
                            : code >= 128 && code < 256           ? 256
                                                                  : 0;
        CHECK(sc_control_right(code) == required);
    }
    CHECK(!sc_control_right(StartEntry) && !sc_control_right(~0u) && !sc_control_right(0x10080));
    ScHandle custom = {.kind = 2, .access = ScUserAccess};
    query.a = 255;
    CHECK(!sc_check_control(&custom, &query, 28, status, 1) && !query.n);
    CHECK(sc_check_control(&toggle, &query, 28, status, 1) == 5 && !query.n);
    query.a = 6;
    CHECK(sc_check_control(&custom, &query, 28, status, 1) == 5 && !query.n);
    CHECK(sc_check_control(&toggle, &query, 28, status, 1) == 1052 && query.n == 28);
    query.n = 0;
    encode(report.data + 8, 4, ScAcceptParam);
    CHECK(!sc_report_status(status, &report, ServiceOwn, 1));
    CHECK(!sc_check_control(&toggle, &query, 28, status, 1) && !query.n);
    query.a = 3;
    CHECK(sc_check_control(&toggle, &query, 28, status, 0) == 1061 && query.n == 28);
    const u32 states[] = {ServicePausing, ServicePaused, ServiceContinuing, ServiceRunning};
    for (unsigned i = 0; i < 4; i++) {
        encode(report.data + 4, 4, states[i]);
        CHECK(!sc_report_status(status, &report, ServiceOwn, 1));
        CHECK(sc_has_process(status[1]) && status[1] == states[i]);
        CHECK(sc_report_status(status, &report, SharedProcess, 1) == 87);
    }
    encode(report.data + 4, 4, ServiceStopping);
    CHECK(sc_report_status(status, &report, ServiceOwn, 1) == 87 && status[1] == ServiceRunning);
    encode(report.data + 8, 4, 0);
    CHECK(!sc_report_status(status, &report, ServiceOwn, 1) && !sc_has_process(status[1]));
    for (unsigned i = 0; i < 4; i++) {
        encode(report.data + 4, 4, states[i]);
        CHECK(sc_report_status(status, &report, ServiceOwn, 1) == 87 &&
              status[1] == ServiceStopping);
    }
    encode(report.data + 4, 4, ServiceStopped);
    CHECK(!sc_report_status(status, &report, ServiceOwn, 1));
    CHECK(sc_check_control(&toggle, &query, 28, status, 1) == 1062 && query.n == 28 &&
          decode(query.data + 4, 4) == ServiceStopped);
}
static void shared(void) {
    service_mode = 1;
    configure_group("One,Two");
    CHECK(group_idle() && service_group.count == 2);
    Message m = {.op = ScName, .a = 0};
    CHECK(group_worker(1, &m, NameUnits * 2) == 1063);
    m = (Message){.op = ScManager, .a = 1};
    CHECK(!issue(&m));
    u64 manager = m.value;
    m = (Message){.op = ScOpen, .value = manager, .a = 4, .b = 6, .n = 6};
    memcpy(m.data, u"TWO", 6);
    CHECK(!issue(&m));
    u64 two = m.value;
    m = label_request(two, 0, u"One");
    CHECK(issue(&m) == 6);
    m = label_request(manager, 1, u"one");
    CHECK(!issue(&m) && label_reply(&m, u"One"));
    m = (Message){.op = ScQuery, .value = two, .n = 36};
    CHECK(request_as(1, &m) == 6);
    m.n = 36;
    CHECK(!issue(&m) && decode(m.data, 4) == 32 && decode(m.data + 4, 4) == 1);
    m = (Message){.op = ScQuery, .value = two, .n = 37};
    CHECK(issue(&m) == 87);
    m = (Message){.op = ScStart, .value = two};
    CHECK(issue(&m) == 5 && !scm.released);
    scm.released = scm.connected = 1;
    m = (Message){.op = ScRegister};
    memcpy(m.data, u"One", 6);
    CHECK(group_worker(1, &m, 6) == 1063);
    SharedService *one = service_group.entries;
    one->started = 1;
    one->status[1] = ServiceStarting;
    CHECK(!group_worker(1, &m, 6) && m.value == GroupStatus);
    m = (Message){.op = ScReport, .value = GroupStatus + 1};
    encode(m.data, 4, 32);
    encode(m.data + 4, 4, 4);
    CHECK(group_worker(1, &m, 28) == 6);
    m.value = (1ul << 32) | GroupStatus;
    CHECK(group_worker(1, &m, 28) == 6);
    m.value = GroupStatus;
    CHECK(!group_worker(1, &m, 28) && one->status[1] == 4 && !group_idle());
    CHECK(service_group.entries[1].status[1] == ServiceStopped);
    m = (Message){.op = ScAcknowledge, .b = 1};
    CHECK(group_worker(1, &m, 0) == 87);
    group_exit();
    CHECK(group_idle() && one->status[3] == 1067 && !service_group.entries[1].status[3]);
    memset(&scm, 0, sizeof scm);
    memset(&service_group, 0, sizeof service_group);
}
static void network_ports(void) {
    service_mode = network_services = 1;
    configure_group("Dnscache,iphlpsvc,netprofm,WinHttpAutoProxySvc");
    Message m = {.op = ScManager, .a = 1};
    CHECK(!issue(&m));
    u64 manager = m.value;
    m = (Message){.op = ScOpen, .a = 0x14, .value = manager, .n = 16, .b = 16};
    memcpy(m.data, u"Dnscache", 16);
    CHECK(issue(&m) == 5);
    m.n = m.b;
    m.a = 4;
    CHECK(!issue(&m));
    u64 reader = m.value;
    m = (Message){.op = ScStart, .value = reader};
    CHECK(issue(&m) == 5);
    net_host.phase = NetServing;
    SharedService *entry = service_group.entries;
    entry->registered = entry->started = 1;
    entry->status[1] = ServiceRunning;
    m = (Message){.op = NetworkReceive, .value = GroupStatus, .n = 272};
    net_host_worker(0, &m);
    CHECK(m.error == 5 && !net_host.ready);
    m = (Message){.op = NetworkReceive, .value = GroupStatus, .n = 271};
    net_host_worker(1, &m);
    CHECK(m.error == 87 && !net_host.ready);
    m = (Message){.op = NetworkReceive, .value = GroupStatus, .n = 272};
    net_host_worker(1, &m);
    CHECK(!m.value && m.c == ~0u && net_host.ready == 1 && !port_ready(0));
    Message *q = &channels[0].pending;
    *q = (Message){.op = ResolveDns, .a = 1, .n = 10, .data = "localhost"};
    CHECK(request_valid(q));
    q->n = 9;
    CHECK(!request_valid(q));
    q->n = 11;
    CHECK(!request_valid(q));
    q->n = 10;
    net_host.active = 1;
    net_host.number = 5;
    CHECK(port_ready(0));
    m = (Message){.op = NetworkReceive, .value = GroupStatus, .n = 272};
    net_host_worker(1, &m);
    CHECK(m.value && net_host.claimed && m.n == 272 && !port_ready(0));
    CHECK(decode(m.data, 4) == 5 && decode(m.data + 12, 4) == 10 && m.data[25] == 0);
    for (unsigned i = 26; i < 272; i++)
        CHECK(!m.data[i]);
    m = (Message){.op = NetworkComplete, .a = 4};
    CHECK(net_host_complete(0, &m, 0) == 87);
    m.a = 5;
    CHECK(net_host_complete(1, &m, 0) == 87);
    m.c = DnsLocal6;
    CHECK(net_host_complete(0, &m, 0) == 13);
    m.c = DnsStation;
    CHECK(net_host_complete(0, &m, 0) == 13);
    m.c = DnsKeys;
    CHECK(net_host_complete(0, &m, 0) == 13);
    m.c = DnsPtr;
    CHECK(net_host_complete(0, &m, 0) == 13);
    m.c = 0;
    m.view = 61;
    CHECK(net_host_complete(0, &m, 0) == 13);
    CHECK(net_host.claimed && net_host.active == 1 && q->n == 10);
    net_host.claimed = 0;
    CHECK(net_host_complete(0, &m, 0) == 87);
    *q = (Message){.op = NetworkQuery, .a = RoutePort, .c = NetInet6};
    CHECK(!request_valid(q));
    q->n = 15;
    CHECK(!request_valid(q));
    q->n = 17;
    CHECK(!request_valid(q));
    q->n = 16;
    q->data[15] = 1;
    CHECK(request_valid(q) && ip_route_exists(q));
    net_host.active = RoutePort + 1;
    net_host.claimed = 1;
    m = (Message){.op = NetworkComplete, .a = 5, .c = IpIndex + 1};
    CHECK(net_host_complete(RoutePort, &m, 0) == 13);
    m.c = IpIndex;
    m.view = 1;
    CHECK(net_host_complete(RoutePort, &m, 0) == 13);
    m.view = 0;
    q->b = 1;
    CHECK(net_host_complete(RoutePort, &m, 0) == 13);
    q->b = 0;
    q->data[10] = q->data[11] = 255;
    q->data[12] = 127;
    CHECK(net_host_complete(RoutePort, &m, 0) == 13);
    q->c = 0;
    CHECK(!request_valid(q));
    q->n = 0;
    CHECK(request_valid(q) && !ip_route_exists(q));
    CHECK(net_host_complete(RoutePort, &m, 0) == 13);
    CHECK(net_host.claimed && net_host.active == RoutePort + 1);
    net_host.claimed = 0;
    entry->status[1] = ServiceStopping;
    m = (Message){.op = NetworkReceive, .value = GroupStatus, .n = 272};
    net_host_worker(1, &m);
    CHECK(m.error == 995 && !m.value);
    *q = (Message){0};
    memset(&net_host, 0, sizeof net_host);
    memset(&scm, 0, sizeof scm);
    memset(&service_group, 0, sizeof service_group);
    service_mode = network_services = 0;
}
static void stored_pipe(void) {
    static PipeStore store;
    pipe_store = &store;
    CHECK(!configure_service_pipe("") && !configure_service_pipe("/A") &&
          !configure_service_pipe("Good/") && !configure_service_pipe("A/B/C") &&
          !configure_service_pipe("Good/../B") && !configure_service_pipe("Good/abc\\dir") &&
          !configure_service_pipe("Bad@/B") &&
          !configure_service_pipe("0123456789/12345678901234567890"));
    CHECK(!service_pipe.ch[0]);
    CHECK(configure_service_pipe("Client/ipc") && !configure_service_pipe("Client/off"));
    CHECK(name_equal_folded(&service_pipe_owner, &(Name){u"CLIENT"}));
    static const u16 path[] = u"\\\\.\\PIPE\\ProtectedPrefix\\Administrators\\CLIENT\\IPC";
    Message create = {.op = NewPipe, .a = 3, .b = 8, .c = 2, .n = sizeof path + 2};
    memcpy(create.data, path, sizeof path - 2);
    Message open = create;
    open.op = OpenDisk;
    open.n -= 4;
    open.b = 0;
    open.c = 3;
    Name name;
    CHECK(pipe_name(&create, &name, 4) && authorized_pipe_name(&name));
    for (unsigned i = 18; i < open.n; i += 2) {
        Message bad = create;
        bad.data[i] = 0;
        CHECK(!pipe_name(&bad, &name, 4));
    }
    Message wrong = create;
    wrong.data[open.n - 2] = 'E';
    CHECK(job_pipe_request(&wrong) && wrong.value == ~0ul && wrong.error == 5);
    Message m = create;
    CHECK(pipe_request(0, &m) && m.error == 5);
    m = create;
    CHECK(pipe_request(1, &m) && m.error == 5);
    m = create;
    m.inherit = 1;
    CHECK(job_pipe_request(&m) && m.error == 5);
    m = create;
    m.a |= 0x40000000;
    CHECK(job_pipe_request(&m) && !m.error && m.value);
    u64 async = m.value;
    CHECK(server_pipe_handle(async) && !server_pipe_handle(async + 4));
    m = (Message){.op = CreatePort, .port_file = async + 4};
    CHECK(job_pipe_request(&m) && m.error == 6 && !m.value);
    m = (Message){.op = QueuePipeRead, .value = async + 4, .n = 1};
    CHECK(job_pipe_request(&m) && m.error == 6 && !m.value && !m.n);
    CHECK(!job_pipe_request(&(Message){.op = QueueDirectory, .value = async}));
    CHECK(!job_pipe_request(&(Message){.op = QueueNetRead, .value = async}));
    CHECK(!job_pipe_request(&(Message){.op = ReadAtDisk, .value = async}));
    m = (Message){.op = CreatePort, .port_file = async, .a = 77};
    CHECK(job_pipe_request(&m) && !m.error && m.value);
    u64 port = m.value;
    m = (Message){.op = CancelRequests, .value = port, .c = 1};
    CHECK(job_pipe_request(&m) && m.error == 6);
    m = (Message){.op = SetPortModes, .value = port, .a = 1};
    CHECK(job_pipe_request(&m) && m.error == 6);
    m = (Message){.op = QueuePipeConnect, .value = port};
    CHECK(job_pipe_request(&m) && m.error == 6);
    release(lookup(2, port));
    release(lookup(2, async));
    CHECK(!server_pipe_handle(async));
    m = create;
    start_installed = 1;
    CHECK(!job_pipe_request(&m));
    start_installed = 0;
    CHECK(job_pipe_request(&m) && !m.error && m.value);
    u64 server = m.value;
    for (unsigned i = 0; i < 3; ++i) {
        m = open;
        m.inherit = !i;
        CHECK(pipe_request(i, &m) && m.error == 5);
    }
    m = open;
    CHECK(!job_pipe_request(&m));
    CHECK(pipe_request(0, &m) && !m.error);
    Handle *client = lookup(0, m.value);
    CHECK(client && client->side && client->pipe == lookup(2, server)->pipe);
    m = (Message){.op = PipePeer, .value = server};
    CHECK(job_pipe_request(&m) && !m.error && m.a == guest_pid(0));
    m = (Message){.op = WriteDisk, .value = server + 4, .n = 2};
    CHECK(job_pipe_request(&m) && m.error == 6 && !m.n);
    CHECK(!job_pipe_request(&(Message){.op = CopyHandle, .value = server}));
    release(client);
    release(lookup(2, server));
    m = (Message){.op = ReadDisk, .value = server, .n = 2};
    CHECK(job_pipe_request(&m) && m.error == 6 && !m.n);
    pipe_store = 0;
    service_pipe_owner = service_pipe = (Name){0};
}
static void stored_network(void) {
    boot_network = service_mode = network_services = 1;
    clients = 3;
    Channel *job = channels + 2;
    CHECK(!call(Pipe2, job->reply, 0, 0));
    configure_group("Dnscache,iphlpsvc,netprofm,WinHttpAutoProxySvc");
    for (unsigned i = 0; i < NetworkPorts; ++i) {
        SharedService *entry = service_group.entries + i;
        entry->registered = entry->started = 1;
        entry->status[1] = ServiceRunning;
    }
    net_host.phase = NetServing;
    job_phase = JobStarting;
    installing.status[1] = ServiceStarting;
    CHECK(!install_request_allowed(ResolveDns));
    approved[2].consumed = 1;
    CHECK(!install_request_allowed(NetworkQuery));
    installing.connected = installing.registered = 1;
    stored_pipe();
    Message *q = &job->pending;
    *q = (Message){.op = NetworkQuery, .a = InstallerPort};
    CHECK(!network_caller(2, q) && !network_caller(1, q));
    *q = (Message){.op = NetworkQuery, .a = RoutePort, .b = 0x0100007f};
    CHECK(install_request_allowed(NetworkQuery) && install_request_allowed(ResolveDns));
    CHECK(!install_request_allowed(NetworkComplete) && !install_request_allowed(NetworkReceive));
    CHECK(!install_request_allowed(NetSocket) && !install_request_allowed(OpenKey));
    CHECK(!network_caller(1, q) && network_caller(2, q));
    start_installed = 1;
    CHECK(!network_caller(2, q) && !install_request_allowed(ResolveDns));
    start_installed = 0;
    channels[0].pending = (Message){.op = NetworkQuery, .a = ProfilePort, .b = 99};
    Message m;
    for (unsigned small = 0; small < 2; ++small) {
        u64 outer = monotonic() + (small ? 4000000000ul : 30000000000ul);
        scm.deadline = outer;
        *q = (Message){.op = NetworkQuery, .a = RoutePort, .b = 0x0100007f};
        CHECK(net_host_submit(2, q) && net_host.requester == 2);
        CHECK(net_host.outer_deadline == outer && (small ? scm.deadline == outer
                                                         : scm.deadline < outer));
        m = (Message){0};
        CHECK(!net_host_receive(RoutePort, &m, ServiceRequestBytes));
        CHECK(m.n == ServiceRequestBytes && decode(m.data + 4, 4) == 0x0100007f);
        m = (Message){.a = net_host.number - 1, .c = IpIndex};
        CHECK(net_host_complete(RoutePort, &m, 0) == 87 && net_host.claimed);
        m.a++;
        CHECK(net_host_complete(ProfilePort, &m, 0) == 87 && net_host.claimed);
        CHECK(!net_host_complete(RoutePort, &m, 0) && m.value == 1);
        CHECK(scm.deadline == outer && !net_host.outer_deadline && !net_host.requester);
        CHECK(!q->op && channels[0].pending.b == 99 && channels[0].pending.op == NetworkQuery);
        CHECK(packet(Read, job->reply[0], &m, 1) && m.op == NetworkQuery && !m.value &&
              m.a == IpIndex);
    }
    job_phase = JobRunning;
    installing.status[1] = ServiceRunning;
    scm.deadline = 0;
    Channel *controller = channels;
    CHECK(!call(Pipe2, controller->reply, 0, 0));
    for (unsigned reverse = 0; reverse < 2; ++reverse) {
        unsigned first = reverse ? 2 : 0, next = 2 - first;
        *q = (Message){.op = NetworkQuery, .a = RoutePort, .b = 0x0100007f};
        controller->pending = (Message){.op = NetworkQuery, .a = ProfilePort};
        CHECK(net_host_submit(first, &channels[first].pending));
        u32 number = net_host.number;
        u64 limit = scm.deadline;
        CHECK(net_host_submit(next, &channels[next].pending));
        CHECK(net_host.requester == first && net_host.queued == next + 1);
        Message extra = {.op = NetworkQuery, .a = ProfilePort};
        CHECK(!net_host_submit(next, &extra) && extra.value == 170);
        CHECK(net_host.queued == next + 1 && scm.deadline == limit);
        for (unsigned n = 0; n < 2; ++n) {
            unsigned owner = n ? next : first;
            unsigned port = owner ? RoutePort : ProfilePort;
            CHECK(net_host.active == 1 + port && net_host.requester == owner);
            m = (Message){0};
            CHECK(!net_host_receive(port, &m, ServiceRequestBytes));
            CHECK(decode(m.data, 4) == number + n);
            m = (Message){.a = number + n, .c = 1};
            CHECK(!net_host_complete(port, &m, 0));
            CHECK(packet(Read, channels[owner].reply[0], &m, 1) && m.op == NetworkQuery &&
                  !m.value && m.a == 1 && m.b == (owner ? 0x0100007f : 0));
        }
        CHECK(!net_host.active && !net_host.queued && !scm.deadline);
    }
    // Closing the controller must not abandon an in-flight service call.
    *q = (Message){.op = NetworkQuery, .a = ProfilePort};
    CHECK(net_host_submit(2, q));
    u64 current = scm.deadline;
    install_disconnect(0);
    CHECK(job_phase == JobStopping && installing.control && net_host.outer_deadline > current);
    u64 end = net_host.outer_deadline;
    CHECK(scm.deadline == current && install_request_allowed(ResolveDns));
    m = (Message){0};
    CHECK(!net_host_receive(ProfilePort, &m, ServiceRequestBytes));
    m = (Message){.a = net_host.number, .b = 1168};
    CHECK(!net_host_complete(ProfilePort, &m, 0) && scm.deadline == end);
    CHECK(packet(Read, job->reply[0], &m, 1) && m.value == 1168);
    CHECK(!call(Close, controller->reply[0], 0, 0) && !call(Close, controller->reply[1], 0, 0));
    installing.status[1] = ServiceStopped;
    CHECK(!install_request_allowed(ResolveDns));
    CHECK(!call(Close, job->reply[0], 0, 0) && !call(Close, job->reply[1], 0, 0));
    memset(channels, 0, sizeof channels);
    memset(&net_host, 0, sizeof net_host);
    memset(&scm, 0, sizeof scm);
    memset(&installing, 0, sizeof installing);
    memset(&service_group, 0, sizeof service_group);
    clients = approved[2].consumed = service_mode = network_services = boot_network = 0;
    job_phase = JobReady;
}
static void installer_queries(void) {
    service_mode = network_services = system_services = 1;
    configure_group("Dnscache,iphlpsvc,netprofm,WinHttpAutoProxySvc,msiserver");
    SharedService *agent = service_group.entries + InstallerPort;
    agent->registered = agent->started = 1;
    agent->status[1] = ServiceRunning;
    Message m = {.op = ScManager, .a = 1, .c = 27};
    CHECK(installer_query(1, &m, 0) == 5);
    net_host.phase = NetServing;
    net_host.active = InstallerPort + 1;
    net_host.number = 27;
    CHECK(installer_query(1, &m, 0) == 5);
    CHECK(!installer_refusal && !inactive_dependency);
    net_host.claimed = 1;
    CHECK(installer_query(0, &m, 0) == 5 && installer_query(2, &m, 0) == 5);
    CHECK(!installer_refusal);
    CHECK(installer_query(1, &m, 1) == 5);
    CHECK(installer_refusal == QueryManagerAccess);
    installer_refusal = 0;
    m.a = 3;
    CHECK(installer_query(1, &m, 0) == 5);
    CHECK(installer_refusal == QueryManagerAccess);
    installer_refusal = 0;
    m.a = 1;
    CHECK(!installer_query(1, &m, 0));
    u64 manager = m.value;
    CHECK(!sc_handle(0, manager) && sc_handle(1, manager));
    m = (Message){.op = ScManager, .a = 1};
    CHECK(!issue(&m));
    u64 other = m.value;
    m = (Message){.op = ScOpen, .value = other, .a = 4, .b = 16, .c = 27};
    memcpy(m.data, u"Dnscache", 16);
    CHECK(installer_query(1, &m, 16) == 6);
    CHECK(installer_refusal == QueryInvalid);
    installer_refusal = 0;
    m.value = manager;
    m.c--;
    CHECK(installer_query(1, &m, 16) == 5);
    CHECK(installer_refusal == QueryScope);
    installer_refusal = 0;
    m.c++;
    m.a = 0x14;
    CHECK(installer_query(1, &m, 16) == 5);
    CHECK(installer_refusal == QueryServiceAccess);
    installer_refusal = 0;
    m.a = 4;
    CHECK(!installer_query(1, &m, 16));
    u64 item = m.value;
    m = (Message){.op = ScQuery, .value = item, .c = 27};
    CHECK(installer_query(1, &m, 35) == 87);
    CHECK(!inactive_dependency);
    installer_refusal = 0;
    CHECK(!installer_query(1, &m, 36));
    CHECK(inactive_dependency && !installer_refusal);
    inactive_dependency = 0;
    CHECK(decode(m.data + 4, 4) == ServiceStopped && !decode(m.data + 28, 4));
    service_group.entries[0].status[1] = ServiceRunning;
    m = (Message){.op = ScQuery, .value = item, .c = 27};
    CHECK(!installer_query(1, &m, 36));
    CHECK(decode(m.data + 4, 4) == ServiceRunning && decode(m.data + 28, 4) == 8);
    CHECK(!inactive_dependency && !installer_refusal);
    const unsigned forbidden[] = {ScConfig, ScControl, ScStart, ScCreate, ScDelete, ScRegister};
    for (unsigned i = 0; i < sizeof forbidden / sizeof *forbidden; i++) {
        m = (Message){.op = forbidden[i], .value = item, .c = 27};
        CHECK(installer_query(1, &m, 0) == 5);
    }
    m = (Message){.op = ScQuery, .value = item, .c = 27};
    CHECK(installer_refusal == QueryOperationAccess);
    installer_refusal = 0;
    net_host.installed = 1;
    CHECK(installer_query(1, &m, 36) == 5);
    net_host.installed = 0;
    agent->status[1] = ServiceStopping;
    CHECK(installer_query(1, &m, 36) == 5);
    agent->status[1] = ServiceRunning;
    release_installer_handles();
    CHECK(sc_handle(0, other) && !sc_handle(1, manager) && !sc_handle(1, item));
    CHECK(installer_query(1, &m, 36) == 6);
    memset(&net_host, 0, sizeof net_host);
    memset(&scm, 0, sizeof scm);
    memset(&service_group, 0, sizeof service_group);
    service_mode = network_services = system_services = 0;
}
static void catalog_rights(void) {
    static const u32 cases[][3] = {
        {0, 1, 0}, {0x80000000, 0x20015, 0x2008d}, {0x40000000, 0x20023, 0x20002},
        {0x20000000, 0x20009, 0x20170}, {0x10000000, ManagerAccess, ServiceAccess},
        {0x02000000, ManagerAccess, ServiceAccess}, {0xc0000000, 0x20037, 0x2008f},
        {0x80000002, 0x20017, 0x2008f}, {0x20000004, 0x2000d, 0x20174},
        {0x02000004, ManagerAccess, ServiceAccess}};
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        u32 result;
        CHECK(catalog_mask(cases[i][0], 1, &result) && result == cases[i][1]);
        CHECK(catalog_mask(cases[i][0], 0, &result) && result == cases[i][2]);
        for (unsigned manager = 0; manager <= 1; manager++) {
            result = 77;
            CHECK(!catalog_mask(cases[i][0] | 0x01000000, manager, &result));
            CHECK(!catalog_mask(cases[i][0] | 0x00100000, manager, &result));
            CHECK(!catalog_mask(cases[i][0] | 0x04000000, manager, &result));
            CHECK(!catalog_mask(cases[i][0] | 0x200, manager, &result));
            CHECK(result == 77);
        }
    }
}
static void private_catalog(void) {
    catalog_rights();
    net_host.active = InstallerPort + 1;
    net_host.number = 41;
    net_host.claimed = 1;
    install_service = 1;
    install_slices = 8;
    Message m = {.op = ScManager, .a = ManagerAccess, .c = 41};
    CHECK(installer_query(1, &m, 0) == 5);
    install_catalog = 1;
    CHECK(installer_query(0, &m, 0) == 5 && installer_query(2, &m, 0) == 5);
    m.a |= 0x40;
    CHECK(installer_query(1, &m, 0) == 5);
    m.a = 0x80000000;
    CHECK(!installer_query(1, &m, 0));
    u64 reader = m.value;
    CHECK(sc_handle(1, reader)->access == 0x20015);
    m = (Message){.op = ScOpen, .value = reader, .a = 0x80000000, .b = 16, .c = 41};
    memcpy(m.data, u"Dnscache", 16);
    CHECK(!installer_query(1, &m, 16) && sc_handle(1, m.value)->access == 0x2008d);
    m = (Message){.op = ScQuery, .value = m.value, .c = 41};
    CHECK(!installer_query(1, &m, 28) && decode(m.data + 4, 4) == ServiceRunning);
    m = (Message){.op = ScOpen, .value = reader, .a = 0x20000000, .b = 16, .c = 41};
    memcpy(m.data, u"Dnscache", 16);
    CHECK(!installer_query(1, &m, 16) && sc_handle(1, m.value)->access == 0x20170);
    m = (Message){.op = ScQuery, .value = m.value, .c = 41};
    CHECK(installer_query(1, &m, 28) == 5);
    m = (Message){.op = ScManager, .a = ManagerAccess, .c = 41};
    CHECK(!installer_query(1, &m, 0));
    u64 manager = m.value;
    CHECK(!sc_handle(0, manager) && !sc_handle(2, manager));
    m = (Message){.op = ScOpen, .value = manager, .a = ServiceAccess, .b = 16, .c = 40};
    memcpy(m.data, u"Dnscache", 16);
    CHECK(installer_query(1, &m, 16) == 5);
    m.c++;
    m.a |= 0x200;
    CHECK(installer_query(1, &m, 16) == 5);
    m.a = ServiceAccess;
    CHECK(installer_query(1, &m, 15) == 87);
    CHECK(!installer_query(1, &m, 16));
    u64 item = m.value;
    CHECK(sc_handle(1, item) && sc_handle(1, item)->kind == CatalogItem);
    m = (Message){.op = ScQuery, .value = item, .c = 41};
    CHECK(!installer_query(1, &m, 36) && decode(m.data + 28, 4) == guest_pid(2));
    installer_refusal = QueryOK;
    service_filename(&network_image, "peer.exe");
    m = (Message){.op = ScConfig, .value = item, .c = 41};
    CHECK(installer_query(1, &m, 0) == 122 && m.b > 64 && m.c == 41);
    m.a = m.b;
    m.b = 0;
    CHECK(!installer_query(1, &m, 0) && m.n == m.a && m.c == 41);
    CHECK(!installer_refusal);
    CHECK(decode(m.data + 4, 4) == 2 && decode(m.data + 16, 8) == 64);
    static const u16 path[] = u"C:\\Inchiki\\peer.exe";
    for (unsigned i = 0; i < sizeof path / sizeof *path; i++)
        CHECK(decode(m.data + 64 + 2 * i, 2) == path[i]);
    for (unsigned view = ReadDelay; view <= ReadProtection; view++) {
        m = (Message){.op = ScConfig, .value = item, .view = view, .c = 41, .a = 3};
        CHECK(installer_query(1, &m, 0) == 122 && m.b == 4 && !m.n && !installer_refusal);
        m.a = 4;
        m.b = 0;
        encode(m.data, 4, 99);
        CHECK(!installer_query(1, &m, 0) && m.n == 4 && !decode(m.data, 4) && !installer_refusal);
        ScHandle unlisted = {.kind = ScStored, .access = ScQueryAccess};
        m.c = 0;
        CHECK(sc_extra(&unlisted, &m, 0) == 50);
        unlisted.kind = GroupHandle;
        unlisted.access = ScQueryStatus;
        CHECK(sc_extra(&unlisted, &m, 0) == 5);
    }
    m = (Message){.op = ScConfig, .value = item, .view = ReadUnknown, .c = 41};
    CHECK(installer_query(1, &m, 0) == 50 && installer_refusal == QueryUnsupported);
    installer_refusal = QueryOK;
    const unsigned forbidden[] = {ScControl, ScStart, ScCreate, ScDelete, ScRegister, ScReport};
    for (unsigned i = 0; i < sizeof forbidden / sizeof *forbidden; i++) {
        m = (Message){.op = forbidden[i], .value = item, .c = 41};
        CHECK(installer_query(1, &m, 0) == 5);
    }
    m = (Message){.op = ScConfig, .value = item, .view = ChangeDescription, .c = 41};
    CHECK(installer_query(1, &m, 0) == 5);
    m.view = KeepDescription;
    CHECK(installer_query(1, &m, 0) == 5);
    CHECK(!scm.control && !scm.issued && service_group.entries[0].status[1] == ServiceRunning);
    m = (Message){.op = ScQuery, .value = item, .c = 41};
    net_host.installed = 1;
    CHECK(installer_query(1, &m, 36) == 5);
    net_host.installed = 0;
    release_installer_handles();
    CHECK(!sc_handle(1, item) && !sc_handle(1, manager));
    CHECK(installer_query(1, &m, 36) == 6);
    net_host.active = net_host.number = net_host.claimed = 0;
    install_service = install_catalog = install_slices = 0;
    installer_refusal = QueryOK;
    memset(&network_image, 0, sizeof network_image);
}
static void split_hosts(void) {
    service_mode = network_services = system_services = split_network = 1;
    clients = 3;
    configure_group("Dnscache,iphlpsvc,netprofm,WinHttpAutoProxySvc,msiserver");
    CHECK(!peer_operation(ReadMedia) && !peer_operation(ReadPackage) &&
          !peer_operation(SealActionMedia) && !peer_operation(DeployFiles) &&
          !peer_operation(Output) && !peer_operation(Input) && !peer_operation(ScOpen) &&
          !peer_operation(ScConfig) && !peer_operation(OpenDisk) && !peer_operation(Launch));
    action_reads = 1;
    CHECK(action_reader(1) && !action_reader(0) && !action_reader(2));
    CHECK(seal_action_media(2) == 5 && action_reads && !seal_action_media(1));
    issued_slice = 1;
    install_slices = 2;
    Message m = {.op = ScName, .a = 2, .value = StepBurst};
    CHECK(!next_install_slice(2, &m, 0) && next_install_slice(1, &m, 0));
    issued_slice = install_slices = 0;
    scm.released = service_group.peer_released = 1;
    scm.deadline = 1;
    m = (Message){.op = ScName};
    CHECK(group_worker(1, &m, 128) == 87 && !group_worker(2, &m, 128));
    m = (Message){.op = ScDispatch};
    CHECK(group_worker(1, &m, 0) == 1056);
    scm.connected = service_group.peer_connected = 1;
    scm.issued = scm.control = 1;
    m = (Message){.op = ScAcknowledge};
    CHECK(group_worker(1, &m, 0) == 87 && scm.control && scm.issued);
    scm.issued = scm.control = 0;
    for (unsigned i = 0; i < SystemPorts; i++) {
        unsigned owner = i == InstallerPort ? 1 : 2;
        CHECK(group_owner(i) == owner);
        SharedService *srv = service_group.entries + i;
        srv->started = 1;
        srv->status[1] = ServiceStarting;
        m = (Message){.op = ScRegister};
        unsigned n = 2 * units(&srv->name);
        memcpy(m.data, srv->name.ch, n);
        CHECK(group_worker(3 - owner, &m, n) == 1083 && !srv->registered);
        CHECK(!group_worker(owner, &m, n) && m.value == GroupStatus + i);
        m = (Message){.op = ScReport, .value = GroupStatus + i};
        encode(m.data, 4, SharedProcess);
        encode(m.data + 4, 4, ServiceRunning);
        CHECK(group_worker(3 - owner, &m, 28) == 6 && srv->status[1] == ServiceStarting);
        CHECK(!group_worker(owner, &m, 28) && srv->status[1] == ServiceRunning);
        ScHandle h = {.kind = GroupHandle + i, .access = 4};
        int defer = 0;
        m = (Message){.op = ScQuery};
        CHECK(!group_action(&h, &m, 36, &defer) && !defer &&
              decode(m.data + 28, 4) == guest_pid(owner));
        m = (Message){.op = NetworkReceive, .value = GroupStatus + i, .n = ServiceRequestBytes};
        net_host_worker(3 - owner, &m);
        CHECK(m.error == 5 && !net_host.ready);
    }
    net_host.phase = NetServing;
    private_catalog();
    channels[2].pid = 1;
    Message *wait = &channels[2].pending;
    *wait = (Message){.op = WaitBatch, .n = (NetworkPorts + 1) * 16};
    for (unsigned i = 0; i <= NetworkPorts; i++) {
        encode(wait->data + 16 * i, 8, i == NetworkPorts ? CONTROL_WAIT : SERVICE_PORT_WAIT + i);
        encode(wait->data + 16 * i + 8, 8, ~0ul);
    }
    CHECK(peer_parked());
    // A gated job and an optional program are never network peers, even
    // when their wait packets contain the same bits as the peer's.
    start_installed = 1;
    clients = 4;
    CHECK(job_worker(2) && !job_worker(3) && !group_channel(2) && group_channel(3));
    CHECK(group_owner(InstallerPort) == 1 && group_owner(0) == 3);
    CHECK(!peer_parked());
    channels[3].pid = 1;
    channels[3].pending = *wait;
    CHECK(peer_parked());
    clients = 5;
    CHECK(!peer_parked());
    deferred.slot = 4;
    CHECK(peer_parked() && !group_channel(4) && !job_worker(4) && program_worker(4));
    action_reads = 1;
    CHECK(!action_reader(0) && action_reader(1) && !action_reader(2) && !action_reader(3) &&
          !action_reader(4));
    action_reads = 0;
    CHECK(group_worker(2, &m, 0) == 1063 && group_worker(4, &m, 0) == 1063);
    memset(&channels[3], 0, sizeof channels[3]);
    deferred.slot = start_installed = 0;
    clients = 3;
    scm.control = 1;
    CHECK(!peer_parked());
    scm.control = 0;
    wait->data[8] = 0;
    CHECK(!peer_parked());
    wait->data[8] = 255;
    encode(wait->data, 8, SERVICE_PORT_WAIT + 1);
    CHECK(!peer_parked());
    memset(channels, 0, sizeof channels);
    memset(&net_host, 0, sizeof net_host);
    memset(&scm, 0, sizeof scm);
    memset(&service_group, 0, sizeof service_group);
    clients = service_mode = network_services = system_services = split_network = 0;
}
static void records(void) {
    u8 buf[ScRecordBytes + IdentityHeader] = {0};
    const u16 value[] = u"child\\job.exe";
    saved_service =
        (ScRecord){.name = {{'A'}}, .display = {{'B', ' ', 'C'}}, .start = 3, .error = 1};
    memcpy(saved_service.image.ch, value, sizeof(value));
    state_scope[0] = 'p';
    unsigned n = save_service_record(buf, 0);
    unsigned used = n + IdentityHeader;
    memset(&saved_service, 0, sizeof(saved_service));
    CHECK(n == ScRecordHeader + 2 + 6 + sizeof(value) - 2);
    for (unsigned size = 8; size < used; size++)
        CHECK(scan_service_record(buf, 0, size) == ~0u);
    CHECK(!saved_service.name.ch[0]);
    state_scope[0] = 0;
    CHECK(scan_service_record(buf, 0, used) == ~0u);
    state_scope[0] = 'p';
    for (unsigned i = 8; i < ScRecordHeader; i++) {
        unsigned old = buf[i];
        buf[i] = 255;
        CHECK(scan_service_record(buf, 0, used) == ~0u);
        buf[i] = old;
    }
    unsigned path = ScRecordHeader + 8;
    encode(buf + path, 2, '\\');
    CHECK(scan_service_record(buf, 0, used) == ~0u);
    encode(buf + path, 2, 'c');
    encode(buf + ScRecordHeader + 2, 2, 0xd800);
    CHECK(scan_service_record(buf, 0, used) == ~0u);
    encode(buf + ScRecordHeader + 2, 2, 'B');
    CHECK(!saved_service.name.ch[0]);
    CHECK(load_service_record(buf, 0, used) == n);
    CHECK(saved_service.name.ch[0] == 'A' && saved_service.display.ch[1] == ' ' &&
          saved_service.image.ch[6] == 'j' && saved_service.start == 3);
    // Version 2 extends the service record with one bounded UTF-16
    // description. Reject truncated, ambiguous or malformed extensions.
    saved_service.description = (Name){{0x65e5, 0x672c}};
    n = save_service_record(buf, 0);
    unsigned old_used = used;
    used = n + IdentityHeader;
    CHECK(used == old_used + 8 && buf[7] == 2);
    saved_service = (ScRecord){0};
    for (unsigned size = 8; size < used; size++)
        CHECK(scan_service_record(buf, 0, size) == ~0u);
    buf[7] = 3;
    CHECK(scan_service_record(buf, 0, used) == ~0u);
    buf[7] = 2;
    for (unsigned len = 0; len < 10; len++) {
        if (len == 6)
            continue;
        encode(buf + ScRecordHeader, 2, len);
        CHECK(scan_service_record(buf, 0, used) == ~0u);
    }
    encode(buf + ScRecordHeader, 2, 6);
    encode(buf + n - 2, 2, 7);
    CHECK(scan_service_record(buf, 0, used) == ~0u);
    encode(buf + n - 2, 2, 0);
    encode(buf + n - 4, 2, 0xd800);
    CHECK(scan_service_record(buf, 0, used) == ~0u && !saved_service.name.ch[0]);
    encode(buf + n - 4, 2, 0x672c);
    CHECK(load_service_record(buf, 0, used) == n && saved_service.description.ch[1] == 0x672c);
    memset(&saved_service, 0, sizeof(saved_service));
    state_scope[0] = 0;
}
static void required_records(void) {
    u8 buf[ScRecordBytes + IdentityHeader] = {0};
    state_scope[0] = 'x';
    archive_capacity = archive_option("4");
    ScRecord record = {.name = {u"Owner"}, .display = {u"Service"}, .image = {u"job.exe"},
                       .start = 2, .error = 1, .bound = 1};
    static const u16 deps[] = u"A\0B\0C\0D\0";
#define DEPS(s) decode_dependencies(&record, (const u8 *)(s), sizeof(s))
    CHECK(DEPS(u"A\0\0B\0") == 13); // early terminator
    CHECK(DEPS(u"A") == 13 && DEPS(u"AB") == 13);
    CHECK(DEPS(u"A\0a\0") == 13 && DEPS(u"+group\0") == 50);
    CHECK(DEPS(u"OWNER\0") == 1059 && DEPS(u"A\0B\0C\0D\0E\0") == 50);
    CHECK(decode_dependencies(&record, (const u8 *)deps, sizeof(deps) - 1) == 13);
    CHECK(!DEPS(deps));
#undef DEPS
    CHECK(sc_requirements(&record) == 1075);
    network_services = 1;
    configure_group("A,b,C,other");
    for (unsigned i = 0; i < 4; ++i) {
        service_group.entries[i].registered = 1;
        service_group.entries[i].status[1] = ServiceRunning;
    }
    CHECK(sc_requirements(&record) == 1075);
    service_group.entries[3].name = (Name){u"D"};
    CHECK(!sc_requirements(&record));
    for (unsigned i = 0; i < 4; ++i) {
        SharedService *dep = service_group.entries + i;
        dep->status[1] = ServiceStopped;
        CHECK(sc_requirements(&record) == 1068);
        dep->status[1] = ServiceRunning;
        dep->registered = 0;
        CHECK(sc_requirements(&record) == 1068);
        dep->registered = 1;
    }
    memset(&service_group, 0, sizeof service_group);
    network_services = 0;
    for (unsigned text = 0; text < 2; ++text) {
        if (text)
            record.description = (Name){u"説明文"};
        saved_service = record;
        unsigned n = save_service_record(buf, 0), used = n + IdentityHeader;
        CHECK(buf[7] == 3 && decode(buf + ScRecordHeader + 2, 2) == sizeof(deps));
        saved_service = (ScRecord){0};
        for (unsigned size = 8; size < used; ++size)
            CHECK(scan_service_record(buf, 0, size) == ~0u);
        encode(buf + ScRecordHeader + 2, 2, 0);
        CHECK(scan_service_record(buf, 0, used) == ~0u);
        encode(buf + ScRecordHeader + 2, 2, sizeof(deps));
        buf[n - 2] = 1;
        CHECK(scan_service_record(buf, 0, used) == ~0u);
        buf[n - 2] = 0;
        buf[18] = 0; // cannot attach dependencies to an unbound service
        CHECK(scan_service_record(buf, 0, used) == ~0u && !saved_service.name.ch[0]);
        buf[18] = 1;
        CHECK(load_service_record(buf, 0, used) == n);
        CHECK(same_name(&saved_service.description, &record.description));
        CHECK(saved_service.dependency_units * 2 == sizeof(deps));
        for (unsigned i = 0; i < saved_service.dependency_units; ++i)
            CHECK(saved_service.dependencies[i] == deps[i]);
    }
    saved_service = (ScRecord){0};
    state_scope[0] = 0;
    archive_capacity = 0;
}
static unsigned acl_entry(u8 *out, unsigned kind, unsigned mask, unsigned sid) {
    GuestSid s;
    CHECK(sid_known(sid, 0, &s));
    unsigned size = 8 + sid_size(&s);
    encode(out, 4, kind | (size << 16));
    encode(out + 4, 4, mask);
    memcpy(out + 8, s.data, size - 8);
    return size;
}
#include "msicommand/storage.h"
static void descriptor_reads(const ScRecord *record) {
    unsigned bytes = ScRelativeHeader + record->protection.dacl;
    const ScRecord old_live = live_config, old_saved = saved_service;
    for (unsigned stored = 0; stored <= 1; stored++) {
        live_config = stored ? (ScRecord){0} : *record;
        saved_service = stored ? *record : (ScRecord){0};
        ScHandle h = {.kind = stored ? ScStored : 2, .access = ScQueryAccess};
        Message ask = {.op = ScConfig, .view = ReadServiceDacl, .a = bytes, .data = {99}};
        CHECK(sc_extra(&h, &ask, 0) == 5 && !ask.n && ask.data[0] == 99);
        h.access = ScReadControl;
        h.owner = 1;
        CHECK(sc_extra(&h, &ask, 0) == 5 && !ask.n);
        h.owner = 0;
        CHECK(sc_extra(&h, &ask, 1) == 87 && !ask.n);
        ask.a = ScMaxDescriptor + 1;
        CHECK(sc_extra(&h, &ask, 0) == 87 && !ask.n);
        ask.a = bytes - 1;
        CHECK(sc_extra(&h, &ask, 0) == 122 && ask.b == bytes && !ask.n && ask.data[0] == 99);
        ask.a++;
        ask.b = 0;
        ask.data[bytes] = 98;
        CHECK(!sc_extra(&h, &ask, 0) && ask.n == bytes && ask.data[bytes] == 98);
        CHECK(decode(ask.data, 4) == 0x80040001 && !decode(ask.data + 4, 8) &&
              !decode(ask.data + 12, 4) && decode(ask.data + 16, 4) == ScRelativeHeader);
        for (unsigned i = 0; i < record->protection.dacl; i++)
            CHECK(ask.data[ScRelativeHeader + i] == record->protection.data[i]);
    }
    live_config = old_live;
    saved_service = old_saved;
}
static void protected_records(void) {
    state_scope[0] = 'p';
    archive_capacity = archive_option("4");
    ScRecord r = {.name = {{'A'}}, .display = {{'D'}}, .image = {{'a','.','e','x','e'}},
                  .start = 2, .error = 1, .bound = 1};
    ScProtection *acl = &r.protection;
    u8 *data = acl->data;
    unsigned n = 8;
    n += acl_entry(data + n, 1, 32, 1);    // deny stop for everyone
    n += acl_entry(data + n, 0, 4 | 32, 11); // query + stop for interactive
    n += acl_entry(data + n, 0, 16, 27);   // users, not guests
    encode(data, 8, 2ul | ((u64)n << 16) | (3ul << 32));
    acl->dacl = n;
    unsigned audit = 8 + acl_entry(data + n + 8, 2 | 0x8000, 32, 1);
    encode(data + n, 8, 2ul | ((u64)audit << 16) | (1ul << 32));
    acl->sacl = audit;
    CHECK(sc_acl_valid(data, n, audit));
    descriptor_reads(&r);
    CHECK(!sc_acl_valid(data, n, audit - 1) && !sc_acl_valid(data, n - 1, 0));
    CHECK(!sc_acl_valid(data, 0, audit) && !sc_acl_valid(data, ScAclBytes + 1, 0));
    CHECK(sc_permits(acl, 0, 4) && !sc_permits(acl, 0, 16) && !sc_event_count);
    CHECK(!sc_permits(acl, 2, 36) && sc_event_count == 1);
    CHECK(sc_events[0].actor == 2 && sc_events[0].requested == 36 &&
          sc_events[0].matched == 32 && sc_events[0].status == 5);
    for (unsigned i = 0; i < ScAuditLimit; ++i)
        CHECK(!sc_permits(acl, 1, 32));
    CHECK(sc_events[0].actor == 1 && sc_event_count == 1 + ScAuditLimit);
    u8 buf[ScRecordBytes + IdentityHeader] = {0};
    saved_service = r;
    unsigned end = save_service_record(buf, 0);
    CHECK(buf[7] == 4);
    saved_service = (ScRecord){0};
    for (unsigned i = 8; i < end + IdentityHeader; ++i)
        CHECK(scan_service_record(buf, 0, i) == ~0u && !saved_service.name.ch[0]);
    for (unsigned i = 0; i < 4; ++i) {
        unsigned off = (unsigned[]){end - audit + 8, end - audit + 9, end - n - audit, 18}[i];
        u8 prior = buf[off];
        buf[off] = 0;
        CHECK(scan_service_record(buf, 0, end + IdentityHeader) == ~0u);
        buf[off] = prior;
    }
    CHECK(scan_service_record(buf, 0, end + IdentityHeader) == end);
    CHECK(sc_permits(&saved_service.protection, 0, 4) &&
          !sc_permits(&saved_service.protection, 0, 32));
    command_records(r);
    saved_service = (ScRecord){0};
    sc_event_count = state_scope[0] = archive_capacity = 0;
}
static void configure(void) {
    service_mode = scm.installed = 1;
    ScHandle h = {.kind = 2, .access = ScChangeAccess};
    ScRecord original = {.name = {u"Job"},
                         .display = {u"Test"},
                         .image = {u"job.exe"},
                         .description = {u"Memo"},
                         .start = 2,
                         .error = 1};
    live_config = original;
    saved_service = (ScRecord){.name = {u"Peer"}, .display = {u"Title"}};
    Message q = {.op = ScConfig, .a = 4, .b = ~0u, .c = ~0u, .view = ChangeSettings};
    memcpy(q.data, u"peer", 8);
    CHECK(sc_extra(&h, &q, 8) == 1078);
    memcpy(q.data, u"TITLE", 10);
    CHECK(sc_extra(&h, &q, 10) == 1078);
    CHECK(sc_extra(&h, &q, 3) == 87);
    CHECK(sc_extra(&h, &q, 2 * NameUnits) == 87);
    encode(q.data, 2, 0xd800);
    CHECK(sc_extra(&h, &q, 2) == 87);
    memcpy(q.data, u"New", 6);
    h.owner = 1;
    CHECK(sc_extra(&h, &q, 6) == 5);
    h.owner = 0;
    service_group.count = 1;
    CHECK(sc_extra(&h, &q, 6) == 5);
    service_group.count = 0;
    boot_service = 1;
    CHECK(sc_extra(&h, &q, 6) == 5);
    boot_service = 0;
    device_mode = 1;
    CHECK(sc_extra(&h, &q, 6) == 5);
    device_mode = 0;
    live_config.bound = 1;
    CHECK(sc_extra(&h, &q, 6) == 50);
    live_config.bound = 0;
    CHECK(!q.value && live_config.start == original.start &&
          same_name(&live_config.display, &original.display));
    CHECK(!sc_extra(&h, &q, 6) && q.value && live_config.start == 4 &&
          same_name(&live_config.display, &(Name){u"New"}));
    q.a = 3;
    q.b = ServiceOwn;
    q.c = 1;
    CHECK(!sc_extra(&h, &q, 0) && live_config.start == 3 &&
          same_name(&live_config.display, &(Name){u"New"}) &&
          same_name(&live_config.image, &original.image) &&
          same_name(&live_config.description, &original.description));
    CHECK(same_name(&saved_service.display, &(Name){u"Title"}));
    saved_service = live_config = (ScRecord){0};
    service_mode = scm.installed = 0;
}
static void watch_burst(void) {
    service_mode = 1;
    configure_group("One,Two");
    Message m = {.op = ScManager, .a = 5};
    CHECK(!issue(&m));
    u64 manager = m.value, handles[2];
    for (unsigned j = 0; j < 2; j++) {
        m = (Message){.op = ScOpen, .value = manager, .a = 4, .b = 6, .n = 6};
        memcpy(m.data, j ? u"Two" : u"One", 6);
        CHECK(!issue(&m));
        handles[j] = m.value;
        m = (Message){.op = ScWatch, .value = handles[j], .a = 8};
        CHECK(request_as(1, &m) == 6);
        CHECK(!issue(&m) && !m.a);
    }
    // Fire the last table entry first and change it again before
    // reading. Both the order and the payload must survive that change.
    SharedService *one = service_group.entries, *two = one + 1;
    two->status[1] = ServiceRunning;
    two->status[2] = 1;
    sc_capture();
    two->status[1] = ServicePaused;
    two->status[2] = 3;
    one->status[1] = ServiceRunning;
    sc_capture();
    CHECK(sc_ready && issue(&(Message){.op = ScReceive, .view = 1}) == 87);
    m = (Message){.op = ScReceive};
    CHECK(request_as(1, &m) == 5 && sc_ready);
    CHECK(!issue(&m) && m.n == 36 && m.value == handles[1] && m.a == 8 && m.c == 1);
    CHECK(decode(m.data + 4, 4) == ServiceRunning && decode(m.data + 8, 4) == 1);
    CHECK(decode(m.data + 28, 4) == guest_pid(1));
    m = (Message){.op = ScReceive};
    CHECK(!issue(&m) && m.value == handles[0] && m.a == 8 && !m.c && !sc_ready);
    m = (Message){.op = ScWatch, .value = handles[0], .a = 8};
    CHECK(!issue(&m) && !m.a);
    one->status[5] = 99;
    sc_capture();
    CHECK(!sc_ready);
    one->status[1] = ServicePausing;
    sc_capture();
    one->status[1] = ServiceRunning;
    sc_capture();
    CHECK(sc_ready);
    CHECK(!issue(&(Message){.op = ScClose, .value = handles[0]}) && !sc_ready);
    m = (Message){.op = ScWatch, .value = handles[1], .a = 64};
    CHECK(!issue(&m) && m.a == 1);
    CHECK(!issue(&(Message){.op = ScUnwatch, .value = handles[1]}) && !sc_tracked && !sc_ready);
    CHECK(issue(&(Message){.op = ScUnwatch, .value = handles[1]}) == 87);
    CHECK(!issue(&(Message){.op = ScClose, .value = handles[1]}));
    CHECK(!issue(&(Message){.op = ScClose, .value = manager}));
    memset(&scm, 0, sizeof scm);
    memset(&service_group, 0, sizeof service_group);
}
static void watch_catalog(void) {
    Message m = {.op = ScManager, .a = 5};
    CHECK(!issue(&m));
    u64 manager = m.value;
    m = (Message){.op = ScWatch, .value = manager, .a = ScCreated};
    CHECK(request_as(1, &m) == 6 && !sc_tracked);
    CHECK(!issue(&m) && !m.a);
    saved_service = (ScRecord){.name = {u"Fixture"},
                               .display = {u"Private"},
                               .protection = {.dacl = 8, .data = {2, 0, 8, 0}}};
    sc_catalog_event(0, ScCreated);
    CHECK(!sc_ready && sc_tracked);
    saved_service.protection = (ScProtection){0};
    sc_catalog_event(0, ScDeleted);
    CHECK(!sc_ready && sc_tracked);
    for (unsigned i = 0; i < NameUnits - 1; i++)
        saved_service.name.ch[i] = 'A' + i % 26;
    Name original = saved_service.name;
    sc_catalog_event(0, ScCreated);
    CHECK(sc_ready);
    saved_service.name = (Name){u"Other"};
    sc_catalog_event(0, ScCreated);
    m = (Message){.op = ScReceive};
    CHECK(!issue(&m) && m.value == manager && m.a == ScCreated && m.n == ScNoticeBytes && !m.c &&
          !sc_ready && !sc_tracked);
    for (unsigned i = 0; i < NameUnits - 1; i++)
        CHECK(decode(m.data + 2 * i, 2) == original.ch[i]);
    m = (Message){.op = ScWatch, .value = manager, .a = ScDeleted};
    CHECK(!issue(&m) && !m.a);
    sc_catalog_event(0, ScDeleted);
    CHECK(sc_ready);
    CHECK(!issue(&(Message){.op = ScClose, .value = manager}) && !sc_ready && !sc_tracked);
    saved_service = (ScRecord){0};
    memset(&scm, 0, sizeof scm);
}
static void watch_deleted(u64 full) {
    Message m = {.op = ScWatch, .value = full, .a = ScDeletePending};
    CHECK(!issue(&m) && !m.a);
    CHECK(!issue(&(Message){.op = ScDelete, .value = full}) && scm.deleted);
    m = (Message){.op = ScReceive};
    CHECK(!issue(&m) && m.value == full && m.a == ScDeletePending && m.b == 1072 && !m.n);
    CHECK(issue(&(Message){.op = ScWatch, .value = full, .a = 8}) == 1072);
}
static void service_sessions(void) {
    CHECK(!sc_control_right(ScSessionChange) && !sc_control_right(ScViewerUp) &&
          !sc_control_right(ScViewerDown));
    Message report = {.op = ScReport};
    encode(report.data, 4, ServiceOwn);
    encode(report.data + 4, 4, ServiceRunning);
    encode(report.data + 8, 4, ScAcceptStop | ScAcceptSession);
    scm.status[1] = ServiceStarting;
    scm.connected = scm.registered = scm.released = 1;
    CHECK(sc_session_change(RemoteConnect) && !scm.control);
    CHECK(sc_report_status(scm.status, &report, ServiceOwn, 0) == 87);
    boot_service = workspace = 1;
    service_client_package[0] = '{';
    CHECK(sc_report_status(scm.status, &report, ServiceOwn, 0) == 87);
    scm.extended = 1;
    CHECK(sc_report_status(installing.status, &report, ServiceOwn, 0) == 87);
    CHECK(!sc_report_status(scm.status, &report, ServiceOwn, 0));
    CHECK(sc_session_change(RemoteConnect) && !scm.control);
    boot_phase = BootServing;
    CHECK(sc_session_change(RemoteConnect) && scm.control == ScViewerUp && scm.deadline);
    CHECK(!sc_session_change(RemoteDisconnect) && scm.control == ScViewerUp);
    Message m = {.op = ScAcknowledge};
    CHECK(own_worker(&scm, &m, 0) == 87 && scm.control == ScViewerUp);
    scm.issued = 1;
    CHECK(own_worker(&scm, &m, 1) == 87 && scm.issued);
    CHECK(!own_worker(&scm, &m, 0) && m.value && !scm.issued && !scm.control && !scm.deadline);
    CHECK(sc_session_change(RemoteDisconnect) && scm.control == ScViewerDown);
    sc_boot_exit(0);
    CHECK(boot_phase == BootDrain && scm.control == ScViewerDown);
    CHECK(sc_session_change(RemoteConnect) && scm.control == ScViewerDown);
    scm.issued = 1;
    m = (Message){.op = ScAcknowledge};
    CHECK(!own_worker(&scm, &m, 0) && m.value && !scm.issued && scm.control == 1 &&
          boot_phase == BootStopping && scm.deadline);
    memset(&scm, 0, sizeof scm);
    service_client_package[0] = boot_service = workspace = boot_phase = 0;
}
void boot(void) {
    service_sessions();
    configure();
    protected_records();
    records();
    required_records();
    network_ports();
    stored_network();
    installer_queries();
    split_hosts();
    ordinary();
    labels();
    enumeration();
    arguments();
    stop_reasons();
    pause_controls();
    shared();
    watch_burst();
    watch_catalog();
    service_mode = 1;
    select_service("/pe/selected.exe");
    Message m = {.op = ScManager, .a = 1};
    CHECK(!issue(&m));
    u64 limited = m.value;
    m = make(limited, u"selected.exe", 4);
    CHECK(issue(&m) == 5);
    m = (Message){.op = ScManager, .a = 3};
    CHECK(!issue(&m));
    u64 admin = m.value;
    m = make(admin, u"other.exe", 4);
    CHECK(issue(&m) == 2 && !scm.installed);
    m = make(admin, u"..\\selected.exe", 4);
    CHECK(issue(&m) == 2 && !scm.installed);
    m = make(admin, u"SELECTED.EXE", 0x10034);
    CHECK(!issue(&m) && scm.refs == 1 && scm.installed && scm.status[1] == 1);
    u64 full = m.value;
    repeated(admin, full);
    m = make(admin, u"selected.exe", 4);
    CHECK(issue(&m) == 1073);
    m = make(limited, u"", 4);
    m.op = ScOpen;
    CHECK(!issue(&m) && scm.refs == 2);
    u64 reader = m.value;
    m = (Message){.op = ScDelete, .value = reader};
    CHECK(issue(&m) == 5 && !scm.deleted);
    watch_deleted(full);
    CHECK(scm.installed && scm.deleted);
    m = make(admin, u"", 4);
    m.op = ScOpen;
    CHECK(issue(&m) == 1072);
    m = (Message){.op = ScClose, .value = full};
    CHECK(!issue(&m) && scm.refs == 1 && scm.installed);
    m.value = full;
    CHECK(issue(&m) == 6);
    m.value = reader;
    CHECK(!issue(&m) && !scm.installed && !scm.deleted);
    m = make(admin, u"", 4);
    m.op = ScOpen;
    CHECK(issue(&m) == 1060);

    // The launcher selects the service type independently of names and
    // extensions. An ordinary service must not select a driver by changing c.
    m = make(admin, u"selected.exe", 0x10034);
    m.c = ServiceKernel;
    CHECK(issue(&m) == 50 && !scm.installed);
    device_mode = service_mode = 1;
    select_service("/private/page.sys");
    m = make(admin, u"page.sys", 0x10034);
    CHECK(issue(&m) == 50 && !scm.installed);
    m = make(admin, u"other.sys", 0x10034);
    m.c = ServiceKernel;
    CHECK(issue(&m) == 2 && !scm.installed);
    m = make(admin, u"PAGE.SYS", ScPauseAccess);
    m.c = ServiceKernel;
    CHECK(issue(&m) == 5 && !scm.installed);
    m = make(admin, u"PAGE.SYS", 0x10034);
    m.c = ServiceKernel;
    CHECK(!issue(&m) && scm.installed && scm.status[0] == ServiceKernel);
    full = m.value;
    CHECK(issue(&(Message){.op = ScWatch, .value = full, .a = 1}) == 50);
    m = (Message){.op = ScDelete, .value = full};
    CHECK(!issue(&m) && scm.deleted);
    m = (Message){.op = ScStart, .value = full};
    CHECK(issue(&m) == 1072 && !scm.released);
    m = (Message){.op = ScClose, .value = full};
    CHECK(!issue(&m) && !scm.installed);
    quit(0);
}
