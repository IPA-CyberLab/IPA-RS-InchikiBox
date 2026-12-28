// The restricted session contains only our embedded fixture. No action,
// device, network, elevation or reboot operations on a reference host.
#include "../msipkg/output.h"
#include <fixture.h>
typedef int(__stdcall *Hook)(Q, D, const W *);
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiSetInternalUI(D, Q *);
API Hook MsiSetExternalUIW(Hook, D, Q);
API int MsiProcessMessage(D, D, D);
API int MsiGetMode(D, D);
static W absolute[512];
static const W file[] = L"EventProbe.msi";
static volatile D calls, matches, tags;
static volatile Q cookie;
static int __stdcall capture(Q arg, D type, const W *value) {
    if (cookie != arg)
        return -1;
    D upper = type >> 24;
    calls++;
    if (upper == 4 && value && same(value, L"item 79"))
        matches |= 1;
    if (upper == 3 && value && same(value, L"item 81"))
        matches |= 2;
    if (upper < 12)
        tags = (tags << 4) | upper;
    return upper == 3 ? 7 : 1;
}
static void field(const char *key, D value) {
    append(key);
    number(value);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 9);
    create(file, package, sizeof(package));
    D n = GetFullPathNameW(file, 512, absolute, 0);
    CHECK(n && n < 512, 20);
    field("initial=", MsiSetInternalUI(0, 0));
    D prior = MsiSetInternalUI(2, 0);
    CHECK(prior && MsiSetInternalUI(0, 0) == 2, 21);
    field(" previous=", prior);
    D session = 0;
    CHECK(!MsiOpenPackageExW(absolute, 1, &session), 22);
    W text[16];
    n = 16;
    CHECK(!MsiGetPropertyW(session, L"UILevel", text, &n) && n == 1 && text[0] >= '0' &&
              text[0] <= '9',
          23);
    field(" level=", text[0] - '0');
    D modes = 0;
    for (D i = 0; i <= 18; i++)
        if (i != 11 && i != 14 && i != 15 && MsiGetMode(session, i))
            modes |= 1u << i;
    field(" modes=", modes);
    D record = MsiCreateRecord(1);
    CHECK(record && !MsiRecordSetStringW(record, 0, L"item [1]") &&
              !MsiRecordSetInteger(record, 1, 79),
          24);
    cookie = 0xdeadc0de12345678ull;
    CHECK(!MsiSetExternalUIW(capture, 0x10, cookie), 25);
    field(" info=", MsiProcessMessage(session, 0x04000000, record));
    CHECK(!MsiRecordSetInteger(record, 1, 81), 26);
    field(" filtered=", MsiProcessMessage(session, 0x03000004, record));
    field(" replace=", MsiSetExternalUIW(capture, 0x08, cookie) == capture);
    field(" user=", MsiProcessMessage(session, 0x03000004, record));
    field(" remove=", MsiSetExternalUIW(0, 0, 0) == capture);
    field(" quiet=", MsiProcessMessage(session, 0x04000000, record));
    field(" calls=", calls);
    field(" matched=", matches);
    field(" order=", tags);
    CHECK(!MsiCloseHandle(record) && !MsiCloseHandle(session), 27);
    field(" restore=", MsiSetInternalUI(prior, 0));
    CHECK(DeleteFileW(file), 28);
    CoUninitialize();
    finish(0);
}
