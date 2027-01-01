// Our own embedded MSI, quiet UI, no installation or custom actions.
#include "../msipkg/output.h"
#include <fixture.h>
typedef int(__stdcall *Record)(Q, D, D);
typedef int(__stdcall *Ansi)(Q, D, const char *);
typedef int(__stdcall *Wide)(Q, D, const W *);
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiSetInternalUI(D, Q *);
API D MsiSetExternalUIRecord(Record, D, Q, Record *);
API Ansi MsiSetExternalUIA(Ansi, D, Q);
API Wide MsiSetExternalUIW(Wide, D, Q);
API int MsiProcessMessage(D, D, D);
static W absolute[512];
static const W file[] = L"UIRecord.msi";
static const Q rcookie = 0x1200000042ull, tcookie = 0x6500000073ull;
enum { User = 0x03000004, UserMask = 8 };
static volatile D ticket, order, flags, response;
static int __stdcall record_hook(Q context, D type, D record) {
    order = order * 10 + 1;
    if (context == rcookie && type == User)
        flags |= 1;
    if (MsiRecordGetFieldCount(record) == 3)
        flags |= 2;
    if (match(record, 0, L"file [1] [2]"))
        flags |= 4;
    if (MsiRecordGetInteger(record, 1) == 79)
        flags |= 8;
    if (match(record, 2, L"ok"))
        flags |= 16;
    if (MsiRecordIsNull(record, 3))
        flags |= 32;
    if (record != ticket)
        flags |= 64;
    // Only the callback's view may change. Never close or retain it.
    MsiRecordSetInteger(record, 1, 987);
    return response;
}
static int equals(const char *a, const char *b) {
    if (!a)
        return 0;
    while (*b && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int __stdcall text_hook(Q context, D type, const char *text) {
    order = order * 10 + 2;
    if (context == tcookie && type == User)
        flags |= 128;
    if (equals(text, "file 79 ok"))
        flags |= 256;
    if (equals(text, "file 79 \x82\xa0"))
        flags |= 512;
    return 6;
}
static int __stdcall wide_hook(Q context, D type, const W *text) {
    order = order * 10 + 3;
    if (context == tcookie && type == User)
        flags |= 1024;
    if (text && same(text, L"file 79 ok"))
        flags |= 2048;
    return 6;
}
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static D send(D session, const W *value, D result) {
    CHECK(!MsiRecordSetStringW(ticket, 0, L"file [1] [2]") && !MsiRecordSetInteger(ticket, 1, 79) &&
              !MsiRecordSetStringW(ticket, 2, value),
          4);
    order = 0;
    flags = 0;
    response = result;
    return MsiProcessMessage(session, User, ticket);
}
static void report(D session, const W *value, D result) {
    field(send(session, value, result));
    field(order);
    field(flags);
    field(MsiRecordGetInteger(ticket, 1) == 79 && match(ticket, 2, value));
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 1);
    create(file, package, sizeof package);
    D n = GetFullPathNameW(file, 512, absolute, 0), old = MsiSetInternalUI(2, 0), session = 0;
    CHECK(n && n < 512 && old && !MsiOpenPackageExW(absolute, 1, &session), 2);
    ticket = MsiCreateRecord(3);
    CHECK(ticket, 3);
    Record previous = record_hook;
    field(!MsiSetExternalUIA(text_hook, UserMask, tcookie));
    field(MsiSetExternalUIRecord(record_hook, UserMask, rcookie, &previous));
    field(!previous);
    report(session, L"ok", 0);
    report(session, L"ok", 7);
    field(MsiSetExternalUIRecord(record_hook, 16, rcookie, &previous));
    field(previous == record_hook);
    report(session, L"ok", 7);
    field(MsiSetExternalUIRecord(0, 0, 0, &previous));
    field(previous == record_hook);
    report(session, L"ok", 0);
    report(session, L"あ", 0);
    field(MsiSetExternalUIA(0, 0, 0) == text_hook);
    field(!MsiSetExternalUIW(wide_hook, UserMask, tcookie));
    field(MsiSetExternalUIRecord(record_hook, UserMask, rcookie, 0));
    report(session, L"ok", 0);
    D successes = 0;
    for (D i = 0; i < 72; ++i)
        if (send(session, L"ok", 0) == 6 && order == 13 && MsiRecordGetInteger(ticket, 1) == 79)
            successes++;
    field(successes);
    field(MsiSetExternalUIRecord(0, 0, 0, 0));
    field(MsiSetExternalUIW(0, 0, 0) == wide_hook);
    CHECK(!MsiCloseHandle(ticket) && !MsiCloseHandle(session), 5);
    CHECK(MsiSetInternalUI(old, 0) && DeleteFileW(file), 6);
    CoUninitialize();
    finish(0);
}
