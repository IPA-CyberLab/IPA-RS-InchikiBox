// This service receives only two UTF-16 strings in a bounded request,
// never an executable path for a custom action or a Linux descriptor.
API D CoInitializeEx(void *, D);
API void CoUninitialize(void);
API D MsiOpenPackageW(const W *, D *);
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiDoActionW(D, const W *);
API D MsiCloseHandle(D);
API D MsiCreateRecord(D);
API D MsiRecordSetInteger(D, D, int);
API int MsiRecordGetInteger(D, D);
#ifdef WITH_STAGE
API D IbStageSessionFiles(D);
#endif
#ifdef WITH_SELECT
#include "../pick/select.h"
#elif defined(WITH_OPTION)
#include "../option/property.h"
#endif
static int initialized;
static D start_installer(void) {
    D status = CoInitializeEx(0, 0);
    if (status > 1)
        return status;
    initialized = 1;
    D h = MsiCreateRecord(1);
    if (!h)
        return 8;
    status = MsiRecordSetInteger(h, 1, GetCurrentThreadId());
    if (!status && (D)MsiRecordGetInteger(h, 1) != GetCurrentThreadId())
        status = 13;
    D closed = MsiCloseHandle(h);
    return status ? status : closed;
}
static D install_request(const Request *r) {
    W path[128];
    if (r->bytes < 8 || r->bytes > sizeof(path) || r->bytes % 2 || r->argument < 2 ||
        r->argument > r->bytes / 2 - 2)
        return 87;
    for (D i = 0; i < r->bytes / 2; i++) {
        path[i] = (B)r->name[2 * i] + 256 * (B)r->name[2 * i + 1];
        if ((!path[i]) != (i + 1 == r->argument || i + 1 == r->bytes / 2))
            return 87;
    }
    D h = 0;
    D status = MsiOpenPackageW(path, &h);
    if (status)
        return status;
#ifdef WITH_SELECT
    status = (r->flags & 0xffff0000) == 0x50000 ? select_request(h, path + r->argument) : 5;
#elif defined(INSTALLER_ONLY)
    if ((r->flags & 0xffff0000) == 0x80000)
        status = install_option(h, path + r->argument);
    else if (r->flags & 0xffff0000)
        status = 5;
    else {
        status = MsiSetPropertyW(h, L"TARGETDIR", path + r->argument);
        if (!status)
            status = MsiDoActionW(h, L"INSTALL");
    }
#elif defined(WITH_OPTION)
    status = (r->flags & 0xffff0000) == 0x80000 ? install_option(h, path + r->argument) : 5;
#else
    status = MsiSetPropertyW(h, L"TARGETDIR", path + r->argument);
    if (!status) {
#ifdef WITH_STAGE
        if (r->flags & 0x10000)
            status = IbStageSessionFiles(h);
        else
#endif
            status = MsiDoActionW(h, L"INSTALL");
    }
#endif
    D closed = MsiCloseHandle(h);
    return status ? status : closed;
}
