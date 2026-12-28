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
static void append(Message *m, const u16 *from, const u16 *to, u32 size) {
    unsigned a = 0, b = 0;
    while (from && from[a])
        a++;
    while (to[b])
        b++;
    u8 *p = m->data + m->n;
    encode(p, 2, a * 2);
    encode(p + 2, 2, b * 2);
    encode(p + 4, 4, size);
    if (a)
        memcpy(p + 8, from, 2 * a);
    memcpy(p + 8 + 2 * a, to, 2 * b);
    m->n += 8 + 2 * (a + b);
    m->b++;
}
static Message batch(void) {
    Message m = {.op = DeployFiles, .a = 52, .c = 1};
    append(&m, 0, u"Docs", 0);
    append(&m, u"A", u"Docs\\First", 4);
    return m;
}
static void content(Message *m, const u16 *dest) {
    unsigned old = m->n;
    append(m, 0, dest, 4);
    encode(m->data + old, 2, DeployInline);
    encode(m->data + m->n, 4, 0x65432100);
    m->n += 4;
}
static void unchanged(void) {
    CHECK(!state_dirty && file_count == 1 && last_file_index == 9 && volume_used == 4);
    CHECK(files[0].length == 4 && decode(files[0].bytes, 4) == 0x12345678);
    CHECK(!files[1].name.ch[0] && !files[2].name.ch[0]);
}
static void check_package_budget(void) {
    clients = 1;
    CHECK(!package_budget(0, 512));
    check_media = 1;
    CHECK(!package_budget(0, 0));
    CHECK(!package_budget(0, VolumeBytes + 1));
    CHECK(!package_budget(1, VolumeBytes));
    clients = 2;
    CHECK(!package_budget(0, VolumeBytes));
    clients = 1;
    CHECK(!package_bytes && !package_calls);
    for (unsigned i = 0; i < PackageBytes / VolumeBytes; i++)
        CHECK(package_budget(0, VolumeBytes));
    CHECK(package_bytes == PackageBytes && !package_budget(0, 1));
    package_bytes = package_calls = 0;
    for (unsigned i = 0; i < PackageCalls; i++)
        CHECK(package_budget(0, 1));
    CHECK(package_bytes == PackageCalls && !package_budget(0, 1));
    package_bytes = package_calls = clients = check_media = 0;
}
void boot(void) {
    check_package_budget();
    clients = 2;
    disk_now = 1000;
    last_file_index = 9;
    file_count = 1;
    files[0] = (MemoryFile){.name = {{'A'}}, .written = 44, .identity = 9};
    CHECK(resize_contents(files, 4));
    encode(files[0].bytes, 4, 0x12345678);
    Message m = batch();
    append(&m, u"other", u"Docs\\Second", 1);
    CHECK(deploy_volume(&m) == 2);
    unchanged();
    m = batch();
    append(&m, u"A", u"docs\\FIRST", 4);
    CHECK(deploy_volume(&m) == 80);
    unchanged();
    m = batch();
    append(&m, u"A", u"..\\Second", 4);
    CHECK(deploy_volume(&m) == 123);
    unchanged();
    m = batch();
    append(&m, u"Docs\\First", u"Docs\\Second", 4);
    CHECK(deploy_volume(&m) == 2);
    unchanged();
    m = batch();
    append(&m, u"A", u"Docs\\Second", 5);
    CHECK(deploy_volume(&m) == 13);
    unchanged();
    m = batch();
    m.n--;
    CHECK(deploy_volume(&m) == 87);
    unchanged();
    m = batch();
    m.n++;
    CHECK(deploy_volume(&m) == 87);
    unchanged();
    m = batch();
    files[0].reservation = volume_capacity;
    CHECK(deploy_volume(&m) == 112);
    unchanged();
    files[0].reservation = 0;
    m = batch();
    content(&m, u"Docs\\Third");
    --m.n;
    CHECK(deploy_volume(&m) == 87);
    unchanged();
    m = batch();
    content(&m, u"Docs\\FIRST");
    CHECK(deploy_volume(&m) == 80);
    unchanged();
    m = batch();
    content(&m, u"..\\Third");
    CHECK(deploy_volume(&m) == 123);
    unchanged();
    m = batch();
    unsigned start = m.n;
    content(&m, u"Docs\\Third");
    encode(m.data + start + 4, 4, ~0u);
    CHECK(deploy_volume(&m) == 87);
    unchanged();
    m = batch();
    handles[0][0].file = files;
    opens[0] = 1;
    CHECK(deploy_volume(&m) == 32);
    unchanged();
    opens[0] = 0;
    m.c = 0;
    CHECK(!deploy_volume(&m));
    unchanged();
    Message q = {.op = NetworkQuery, .a = InstallerPort, .b = 2, .c = 0xaa64, .n = 8};
    q.data[0] = 'x';
    q.data[4] = 'y';
    CHECK(!request_valid(&q));
    system_services = network_services = 1;
    CHECK(request_valid(&q));
    q.n = 258;
    CHECK(!request_valid(&q));
    q.n = 8;
    q.data[2] = 1;
    CHECK(!request_valid(&q));
    net_host.phase = NetServing;
    net_host.number = 52;
    net_host.active = InstallerPort + 1;
    net_host.claimed = 1;
    service_group.entries[InstallerPort].status[1] = ServiceRunning;
    m = batch();
    deploy_request(0, &m);
    CHECK(m.value == 5);
    unchanged();
    m = batch();
    m.a = 51;
    deploy_request(1, &m);
    CHECK(m.value == 5);
    unchanged();
    m = batch();
    net_host.active = RoutePort + 1;
    deploy_request(1, &m);
    CHECK(m.value == 5);
    unchanged();
    net_host.active = InstallerPort + 1;
    m = batch();
    append(&m, u"A", u"Docs\\Second", 4);
    deploy_request(1, &m);
    CHECK(!m.value && net_host.installed && state_dirty && last_file_index == 12 &&
          volume_used == 12);
    CHECK(file_count == 4 && files[1].directory && files[3].written == 44 &&
          files[2].created == 1000);
    CHECK(files[2].bytes != files[3].bytes && files[0].bytes != files[2].bytes);
    CHECK(decode(files[3].bytes, 4) == 0x12345678);
    files[2].bytes[0] = 0;
    CHECK(files[3].bytes[0] == 0x78 && files[0].bytes[0] == 0x78);
    m = batch();
    deploy_request(1, &m);
    CHECK(m.value == 5 && last_file_index == 12);
    m = (Message){.op = DeployFiles, .a = 52, .c = 1};
    content(&m, u"Docs\\Third");
    CHECK(!deploy_volume(&m) && file_count == 5 && volume_used == 16);
    memset(m.data, 0, m.n);
    CHECK(decode(files[4].bytes, 4) == 0x65432100 && files[4].length == 4 && !files[4].directory &&
          files[4].written == disk_now && files[4].attributes == 0x20);
    quit(0);
}
