#include "../wsa/api.h"
typedef struct Record {
    struct Record *next;
    void *name;
    W type, length;
    D flags, ttl, reserved;
    union {
        B ip6[16];
        D ip;
        void *target;
    } data;
} Record;
_Static_assert(__builtin_offsetof(Record, data) == 32, "DNS_RECORD data");
API D DnsQuery_A(const char *, W, D, void *, Record **, void *);
API D DnsQuery_UTF8(const char *, W, D, void *, Record **, void *);
API D DnsQuery_W(const W *, W, D, void *, Record **, void *);
API D DnsQueryConfig(D, D, W *, void *, void *, D *);
API void DnsFree(void *, D);
API void *LocalFree(void *);
API int GetComputerNameW(W *, D *);
static W name[256], label[64];
static int match(const W *a, const W *b) {
    for (D i = 0; i < 64; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static int loop6(Record *r, D flags) {
    if (!r || r->type != 28 || r->length != 16 || r->flags != flags || !r->ttl || r->ttl > 60)
        return 0;
    for (D i = 0; i < 15; i++)
        if (r->data.ip6[i])
            return 0;
    return r->data.ip6[15] == 1;
}
static void private_checks(void) {
    D n = 64;
    CHECK(GetComputerNameW(label, &n) && n == 15 && match(name, label), 10);
    char *ascii;
    n = 0;
    CHECK(!DnsQueryConfig(13, 1, 0, 0, &ascii, &n) && n == 16, 11);
    for (int i = 0; i < 16; i++)
        CHECK(ascii[i] == label[i], 12);
    CHECK(!LocalFree(ascii), 13);
    n = 4;
    D list = 1;
    CHECK(!DnsQueryConfig(6, 0, 0, 0, &list, &n) && !list && n == 4, 14);
    n = 8;
    label[0] = 0xffff;
    CHECK(DnsQueryConfig(12, 0, 0, 0, label, &n) == 234 && n == 32 && label[0] == 0xffff, 15);
    Record *r = (Record *)1;
    CHECK(DnsQuery_W(name, 1, 32, 0, &r, 0) == 9501 && !r, 20);
    CHECK(!DnsQuery_W(name, 1, 0, 0, &r, 0), 21);
    CHECK(r && match(name, r->name) && r->flags == 9 && r->ttl && r->ttl <= 60, 22);
    r->next = r;
    r->name = (void *)1;
    DnsFree(r, 1);
    CHECK(!DnsQuery_A("LOCALHOST.", 1, 8, 0, &r, 0) && r->flags == 25 && r->ttl == 60, 23);
    DnsFree(r, 1);
    CHECK(!DnsQuery_UTF8("localhost", 255, 16, 0, &r, 0), 24);
    CHECK(loop6(r->next, 17) && !r->next->next && r->flags == 17 && r->data.ip == 0x0100007f, 25);
    r->next->next = r;
    r->next->name = (void *)1;
    DnsFree(r, 1);
    CHECK(!DnsQuery_W(L"1.0.0.127.in-addr.arpa.", 12, 0, 0, &r, 0), 26);
    CHECK(r->type == 12 && r->length == 8 && match(r->data.target, L"localhost"), 27);
    DnsFree(r, 1);
    CHECK(!DnsQuery_A("localhost", 28, 0, 0, &r, 0) && loop6(r, 25) && !r->next, 30);
    DnsFree(r, 1);
    CHECK(!DnsQuery_W(name, 28, 0, 0, &r, 0) && loop6(r, 9) && match(name, r->name), 41);
    DnsFree(r, 1);
    CHECK(DnsQuery_W(name, 28, 32, 0, &r, 0) == 9501 && !r, 42);
    CHECK(!DnsQuery_W(L"1.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.ip6.arpa.",
                      12, 0, 0, &r, 0),
          43);
    CHECK(!r->next && r->type == 12 && r->length == 8 && match(r->data.target, L"localhost"), 44);
    DnsFree(r, 1);
    CHECK(DnsQuery_A("localhost", 28, 256, 0, &r, 0) == 9852 && !r, 45);
    CHECK(DnsQuery_A("absent.invalid.", 28, 0, 0, &r, 0) == 9003 && !r, 46);
    for (int i = 0; i < 13; ++i) {
        CHECK(!DnsQuery_UTF8("LOCALHOST.", 28, 0, 0, &r, 0) && loop6(r, 17), 47);
        DnsFree(r, 1);
        CHECK(!DnsQuery_UTF8("LOCALHOST.", 1, 0, 0, &r, 0) && r->data.ip == 0x0100007f, 48);
        DnsFree(r, 1);
    }
    CHECK(DnsQuery_A("localhost", 1, 256, 0, &r, 0) == 9852 && !r, 31);
    CHECK(DnsQuery_A("example.net", 1, 0, 0, &r, 0) == 9852 && !r, 32);
    CHECK(DnsQuery_A("absent.invalid.", 1, 0, 0, &r, 0) == 9003 && !r, 33);
    CHECK(DnsQuery_A("a..b", 1, 0, 0, &r, 0) == 123 && !r, 34);
    CHECK(DnsQuery_A("a/b", 1, 0, 0, &r, 0) == 9560 && !r, 35);
    CHECK(DnsQuery_A("localhost", 1, 16 | 8, 0, &r, 0) == 87 && !r, 36);
    CHECK(DnsQuery_A("localhost", 1, 0, &list, &r, 0) == 50 && !r, 37);
    for (int i = 0; i < 560; i++) {
        CHECK(!DnsQuery_W(name, 1, 0, 0, &r, 0) && r && !r->next, 38);
        DnsFree(r, 1);
    }
}
void start(void) {
    D n = sizeof(name);
    CHECK(!DnsQueryConfig(12, 0, 0, 0, name, &n) && name[0] && n <= sizeof(name), 1);
    // Cache-only query. Do not inspect the runner's external resolver list,
    // print the computer name, or attempt a network query on a reference OS.
    Record *r = 0;
    CHECK(!DnsQuery_W(L"localhost", 1, 16, 0, &r, 0) && r, 2);
    CHECK(r->type == 1 && r->length == 4 && r->data.ip == 0x0100007f, 3);
    DnsFree(r, 1);
    const W *cmd = GetCommandLineW();
    D end = 0;
    while (cmd[end])
        ++end;
    if (end >= 8 && match(cmd + end - 8, L" private"))
        private_checks();
    ExitProcess(0);
}
