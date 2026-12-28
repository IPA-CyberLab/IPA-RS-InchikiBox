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
            quit(__LINE__);                                                                        \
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
static void shared(void) {
    service_mode = 1;
    configure_group("One,Two");
    CHECK(group_idle() && service_group.count == 2);
    Message m = {.op = ScName, .a = 0};
    CHECK(group_worker(&m, NameUnits * 2) == 1063);
    m = (Message){.op = ScManager, .a = 1};
    CHECK(!issue(&m));
    u64 manager = m.value;
    m = (Message){.op = ScOpen, .value = manager, .a = 4, .b = 6, .n = 6};
    memcpy(m.data, u"TWO", 6);
    CHECK(!issue(&m));
    u64 two = m.value;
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
    CHECK(group_worker(&m, 6) == 1063);
    SharedService *one = service_group.entries;
    one->started = 1;
    one->status[1] = ServiceStarting;
    CHECK(!group_worker(&m, 6) && m.value == GroupStatus);
    m = (Message){.op = ScReport, .value = GroupStatus + 1};
    encode(m.data, 4, 32);
    encode(m.data + 4, 4, 4);
    CHECK(group_worker(&m, 28) == 6);
    m.value = (1ul << 32) | GroupStatus;
    CHECK(group_worker(&m, 28) == 6);
    m.value = GroupStatus;
    CHECK(!group_worker(&m, 28) && one->status[1] == 4 && !group_idle());
    CHECK(service_group.entries[1].status[1] == ServiceStopped);
    m = (Message){.op = ScAcknowledge, .b = 1};
    CHECK(group_worker(&m, 0) == 87);
    group_exit();
    CHECK(group_idle() && one->status[3] == 1067 && !service_group.entries[1].status[3]);
    memset(&scm, 0, sizeof scm);
    memset(&service_group, 0, sizeof service_group);
}
void boot(void) {
    ordinary();
    shared();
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
    m.value = full;
    CHECK(!issue(&m) && scm.installed && scm.deleted);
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
    m = make(admin, u"PAGE.SYS", 0x10034);
    m.c = ServiceKernel;
    CHECK(!issue(&m) && scm.installed && scm.status[0] == ServiceKernel);
    full = m.value;
    m = (Message){.op = ScDelete, .value = full};
    CHECK(!issue(&m) && scm.deleted);
    m = (Message){.op = ScStart, .value = full};
    CHECK(issue(&m) == 1072 && !scm.released);
    m = (Message){.op = ScClose, .value = full};
    CHECK(!issue(&m) && !scm.installed);
    quit(0);
}
