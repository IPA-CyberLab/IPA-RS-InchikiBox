// This test operates only on --device's memory-backed page. Never install.
#include "../handleinfo/api.h"
#include "../buffered/shared.h"
API U NtCreateFile(H *, U, void *, IO *, const Q *, U, U, U, U, void *, U);
API U NtDeviceIoControlFile(H, H, H, H, IO *, U, const void *, U, H, U);
API int GetHandleInformation(H, U *);
typedef struct {
    W length, max;
    const W *text;
} String;
typedef struct {
    U size;
    H root;
    String *name;
    U flags;
    H security, qos;
} Attr;
static String name;
static Attr attr = {sizeof(Attr), 0, &name, 64, 0, 0};
static const W device[] = L"\\Device\\IBPage";
static const W alias[] = L"\\??\\ibPAGE";
static H acquire(int create, const W *s, H root, U mode, U options, U expected) {
    U n = 0;
    while (s[n])
        n++;
    name.text = s;
    name.length = name.max = 2 * n;
    attr.root = root;
    H opened = INVALID;
    prepare();
    U status = create ? NtCreateFile(&opened, 0x100003, &attr, &io, 0, 128, 3, mode, options, 0, 0)
                      : NtOpenFile(&opened, 0x100003, &attr, &io, 3, options);
    CHECK(status == expected, 30 + create);
    CHECK(GetLastError() == MARK, 32);
    if (expected) {
        CHECK(io.status == MARK && io.information == MARK && opened == INVALID, 33);
    } else {
        CHECK(!io.status && io.information == 1 && opened != INVALID, 34);
    }
    return opened;
}
static void position(H h, Q wanted, U opens) {
    Q offset = ~0ull;
    CHECK(!NtQueryInformationFile(h, &io, &offset, 8, 14) && offset == wanted &&
              io.information == 8,
          40);
    ReportData report;
    CHECK(!NtDeviceIoControlFile(h, 0, 0, 0, &io, Report, 0, 0, &report, sizeof report), 41);
    CHECK(report.position == wanted && report.opens == opens && report.closes + 1 == opens, 42);
    CHECK(report.access == 0x100003 && report.options == 0x1000060 && report.share == 3, 43);
}
void start(void) {
    acquire(0, L"\\??\\IBPageMissing", 0, 1, 0x60, 0xc0000034u);
    acquire(0, L"\\Device\\IBPage\\sub", 0, 1, 0x60, 0xc000003au);
    acquire(0, L"\\Device\\..", 0, 1, 0x60, 0xc000003au);
    acquire(0, L"\\??\\C:\\outside", 0, 1, 0x60, 0xc000003au);
    acquire(1, alias, 0, 2, 0x60, 0xc00000bbu);
    acquire(1, device, 0, 1, 0x21, 0xc00000bbu);
    acquire(0, alias, (H)4, 1, 0x60, 0xc00000bbu);
    attr.flags = 66;
    H first = acquire(0, alias, 0, 1, 0x60, 0);
    U flags;
    CHECK(GetHandleInformation(first, &flags) && flags == 1, 51);
    position(first, 0, 1);
    acquire(0, device, 0, 1, 0x60, 0xc0000022u);
    Q offset = 0x100000008ull;
    CHECK(!NtSetInformationFile(first, &io, &offset, 8, 14), 52);
    position(first, offset, 1);
    CHECK(SetFilePointerEx(first, -0x100000004ll, &offset, 1) && offset == 4, 53);
    position(first, 4, 1);
    CHECK(!SetFilePointerEx(first, -5, 0, 1) && GetLastError() == 131, 54);
    CHECK(!SetFilePointerEx(first, 0, 0, 2) && GetLastError() == 50, 55);
    position(first, 4, 1);
    U n;
    CHECK(WriteFile(first, "disk", 4, &n, 0) && n == 4, 56);
    position(first, 8, 1);
    CHECK(!NtClose(first), 57);
    attr.flags = 64;
    H second = acquire(1, device, 0, 1, 0x60, 0);
    position(second, 0, 2);
    CHECK(ReadFile(second, &data, 8, &n, 0) && n == 8, 58);
    CHECK(!data.x[0] && data.x[1] == 0x6b736964, 59);
    CHECK(!NtClose(second), 60);
    H third = acquire(0, L"\\DosDevices\\IBPage", 0, 1, 0x60, 0);
    position(third, 0, 3);
    CHECK(CloseHandle(third), 61);
    ExitProcess(0);
}
