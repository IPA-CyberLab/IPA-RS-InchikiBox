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
static unsigned issue(Message *m) {
    int pending = 0;
    unsigned n = m->n;
    m->n = 0;
    unsigned status = service_controller(m, n, &pending);
    CHECK(!pending);
    return status;
}
static Message make(u64 manager, const u16 *alias, unsigned access) {
    Message m = {.op = ScCreate, .value = manager, .a = access, .b = 4, .n = 4};
    memcpy(m.data, u"試験", 4);
    while (*alias) {
        encode(m.data + m.n, 2, *alias++);
        m.n += 2;
    }
    return m;
}
void boot(void) {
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
    quit(0);
}
