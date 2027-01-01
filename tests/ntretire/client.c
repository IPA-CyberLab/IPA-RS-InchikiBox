// The NT object name is counted. The sentinel must not enter the name.
#include "../filechange/api.h"
#include "../msipkg/report.h"
typedef struct {
    W length, max;
    W *text;
} String;
typedef struct {
    D size;
    Q root;
    String *name;
    D attributes;
    Q security, qos;
} Object;
typedef struct {
    D status;
    Q info;
} Io;
_Static_assert(sizeof(Object) == 48 && sizeof(String) == 16 && sizeof(Io) == 16, "NT ABI");
API D GetCurrentDirectoryW(D, W *);
API D NtCreateFile(Q *, D, Object *, Io *, Q *, D, D, D, D, Q, D);
API D NtOpenFile(Q *, D, Object *, Io *, D, D);
API D NtClose(Q);
static W path[320] = L"\\??\\";
static const W suffix[] = L"\\retire.bin";
static Object attr;
static String name;
static Io block;
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
enum { Sync = 0x60, Retire = 0x1000, Access = 0x00110003 };
static void trial(D by_create) {
    Q h = 0, second = 0, late = 0;
    if (!by_create) {
        D rc = NtCreateFile(&h, Access, &attr, &block, 0, 128, 7, 2, Sync, 0, 0);
        CHECK(!rc && !NtClose(h), 3);
    }
    D rc = by_create ? NtCreateFile(&h, Access, &attr, &block, 0, 128, 7, 2, Sync | Retire, 0, 0)
                     : NtOpenFile(&h, Access, &attr, &block, 7, Sync | Retire);
    field(rc);
    if (rc) {
        if (!by_create)
            CHECK(DeleteFileW(suffix + 1), 4);
        return;
    }
    field((D)block.info);
    D value = 0x91384d56, got = 0, n;
    CHECK(WriteFile(h, &value, 4, &n, 0) && n == 4, 5);
    field(NtOpenFile(&late, Access, &attr, &block, 3, Sync));
    CHECK(!NtOpenFile(&second, Access, &attr, &block, 7, Sync), 6);
    CHECK(!NtClose(h), 7);
    field(NtOpenFile(&late, Access, &attr, &block, 7, Sync));
    field(ReadFile(second, &got, 4, &n, 0) && n == 4 && value == got);
    CHECK(!NtClose(second), 8);
    field(NtOpenFile(&late, Access, &attr, &block, 7, Sync));
}
void start(void) {
    D n = GetCurrentDirectoryW(260, path + 4);
    CHECK(n >= 3 && n < 260, 1);
    n += 4;
    for (D i = 0; i < sizeof suffix / 2 - 1; i++)
        path[n++] = suffix[i];
    path[n] = '!';
    name.length = 2 * n;
    name.max = sizeof path;
    name.text = path;
    attr.size = sizeof attr;
    attr.attributes = 64;
    attr.name = &name;
    Q h = 0;
    field(NtCreateFile(&h, Access & ~0x10000u, &attr, &block, 0, 128, 7, 2, Sync | Retire, 0, 0));
    trial(1);
    trial(0);
    finish(0);
}
