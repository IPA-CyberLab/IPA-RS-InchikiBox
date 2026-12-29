// Original service host for InchikiBox. This executable uses only the
// designated service channel and documented Windows API calls.
#include "net.h"
#include "resolver.h"
#include "adapters.h"
#ifdef WITH_INSTALLER
#include "../system/installer.h"
#endif
typedef struct {
    H handle;
    Status status;
} Service;
static Service services[Count];
static D control(D code, D kind, H data, H context) {
    (void)kind;
    (void)data;
    Service *s = context;
    if (code == 1) {
        s->status.state = 3;
        s->status.accepted = 0;
        s->status.checkpoint = 1;
        s->status.hint = 1000;
    } else if (code != 4)
        return 120;
    return SetServiceStatus(s->handle, &s->status) ? 0 : GetLastError();
}
static D execute(unsigned role, const Request *request, Reply *reply) {
    switch (role) {
#ifndef INSTALLER_ONLY
    case Dns:
        return resolve(request, reply);
    case Routes:
        return route(request, reply);
    case Profiles:
        return profile(request, reply);
    case AutoProxy:
        return discover(request, reply);
#else
    (void)reply;
#endif
#ifdef WITH_INSTALLER
    case Installer:
        return request->number ? install_request(request) : start_installer();
#endif
    }
    return 87;
}
static void run(unsigned role, D argc, W **argv) {
    Service *s = services + role;
    CHECK(argc == 1 && argv && argv[0], 71);
    s->handle = RegisterServiceCtrlHandlerExW(argv[0], control, s);
    CHECK(s->handle, 72);
    s->status.type = 32;
    s->status.state = 2;
    s->status.checkpoint = 1;
    s->status.hint = 2000;
    CHECK(SetServiceStatus(s->handle, &s->status), 73);
    // Verify the local network dependencies before accepting clients.
    Request check;
#ifdef WITH_INSTALLER
    check.number = 0;
#endif
    check.argument = check.flags = check.bytes = 0;
    if (role == Dns) {
        check.bytes = 10;
        check.argument = 1;
        for (D i = 0; i < check.bytes; i++)
            check.name[i] = "localhost"[i];
    } else if (role == Routes)
        check.argument = 0x0100007f;
    else if (role == AutoProxy)
        check.argument = 3;
    Reply first = {0};
    D startup = execute(role, &check, &first);
    if (role == AutoProxy && startup == 12180)
        startup = 0; // discovery completed and there is no WPAD source
    if (!startup) {
        s->status.state = 4;
        s->status.accepted = 1;
        s->status.checkpoint = s->status.hint = 0;
        CHECK(SetServiceStatus(s->handle, &s->status), 74);
        Request request;
        while (IbReceiveServiceRequest(s->handle, &request, sizeof request)) {
            Reply result = {0};
            D code = execute(role, &request, &result);
            CHECK(IbCompleteServiceRequest(s->handle, request.number, code, result.value,
                                           result.detail),
                  75);
        }
        D error = GetLastError();
        if (error != 995 || s->status.state != 3)
            startup = error ? error : 1067;
    }
#ifdef WITH_INSTALLER
    if (role == Installer && initialized)
        CoUninitialize();
#endif
    s->status.state = 1;
    s->status.code = startup;
    s->status.accepted = s->status.hint = s->status.checkpoint = 0;
    CHECK(SetServiceStatus(s->handle, &s->status), 76);
}
static void resolver_main(D argc, W **argv) {
    run(Dns, argc, argv);
}
static void route_main(D argc, W **argv) {
    run(Routes, argc, argv);
}
static void profile_main(D argc, W **argv) {
    run(Profiles, argc, argv);
}
static void proxy_main(D argc, W **argv) {
    run(AutoProxy, argc, argv);
}
#ifdef WITH_INSTALLER
static void installer_main(D argc, W **argv) {
    run(Installer, argc, argv);
}
#endif
#ifdef INSTALLER_ONLY
static Dispatch entries[] = {{L"msiserver", installer_main}, {0, 0}};
#else
static Dispatch entries[] = {{L"Dnscache", resolver_main},
                             {L"iphlpsvc", route_main},
                             {L"netprofm", profile_main},
                             {L"WinHttpAutoProxySvc", proxy_main},
#ifdef WITH_INSTALLER
                             {L"msiserver", installer_main},
#endif
                             {0, 0}};
#endif
void start(void) {
    CHECK(StartServiceCtrlDispatcherW(entries), 77);
#ifdef INSTALLER_ONLY
    unsigned first = Installer;
#else
    unsigned first = 0;
#endif
    for (unsigned i = first; i < Count; i++)
        CHECK(services[i].status.state == 1 && !services[i].status.code, 78);
    ExitProcess(0);
}
