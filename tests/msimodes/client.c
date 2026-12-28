// Only run in InchikiBox. Change local MSI flags in two restricted
// handles, without requesting a service, installation or OS restart.
#include "../msipkg/output.h"
#include <fixture.h>
API D MsiSetMode(D, D, int);
API int MsiGetMode(D, D);
static const W name[] = L"ModeProbe.msi";
static D mask(D h) {
    return !!MsiGetMode(h, 6) + 2 * !!MsiGetMode(h, 7);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    create(name, package, sizeof(package));
    D h = 0, peer = 0;
    CHECK(!MsiOpenPackageExW(name, 1, &h) && !MsiOpenPackageExW(name, 1, &peer), 11);
    CHECK(!mask(h) && !mask(peer), 12);
    CHECK(!MsiSetMode(h, 6, 1) && mask(h) == 1 && !mask(peer), 13);
    CHECK(!MsiSetMode(peer, 7, 1) && mask(h) == 1 && mask(peer) == 2, 14);
    CHECK(!MsiSetMode(h, 7, 1) && mask(h) == 3, 15);
    CHECK(!MsiSetMode(h, 6, 0) && mask(h) == 2, 16);
    CHECK(MsiSetMode(h, 3, 0) == 87 && mask(h) == 2 && MsiGetMode(h, 3), 17);
    CHECK(!MsiSetMode(h, 7, 0) && !mask(h), 18);
    CHECK(!MsiSetMode(peer, 7, 0) && !mask(peer), 19);
    CHECK(!MsiCloseHandle(peer) && MsiSetMode(peer, 7, 0) == 6, 20);
    CHECK(!MsiCloseHandle(h), 21);
    CHECK(!MsiOpenPackageExW(name, 1, &h) && !mask(h) && !MsiCloseHandle(h), 22);
    CHECK(DeleteFileW(name), 23);
    CoUninitialize();
    append("msi flags independent");
    finish(0);
}
