#include "../services/winsvc.h"
typedef unsigned long long Q;
#include "../policyview/policy.h"
static Status status = {16, 2, 0, 0, 0, 1, 1500};
static H control, stop;
static Q policy;
static D phases;
static D handler(D command, D type, H data, H context) {
    CHECK(!type && !data && context == &status, 60);
    if (command == 4) {
        CHECK(phases < 2, 61);
        if (!phases)
            CHECK(!LsaOpenPolicy(0, &attributes, 0x811, &policy), 75);
        void *guest = guest_sid(policy);
        if (phases == 0) {
            Unicode pair[] = {USTR(L"SeServiceLogonRight"), USTR(L"SeMissingRight")};
            CHECK(LsaAddAccountRights(policy, guest, pair, 2) == 0xc0000060u, 62);
            void **test = 0;
            D count = 0;
            CHECK(LsaEnumerateAccountsWithUserRight(policy, &system_right, &test, &count) ==
                      0x8000001au,
                  63);
            CHECK(!LsaAddAccountRights(policy, guest, &system_right, 1), 64);
        } else
            CHECK(!LsaRemoveAccountRights(policy, guest, 0, &system_right, 1), 65);
        phases++;
        CHECK(SetServiceStatus(control, &status), 66);
        return 0;
    }
    if (command != 1)
        return 120;
    CHECK(phases == 2, 67);
    status.state = 3;
    status.accepted = 0;
    status.checkpoint = 1;
    status.hint = 1000;
    CHECK(SetServiceStatus(control, &status), 68);
    CHECK(SetEvent(stop), 69);
    return 0;
}
static void service_main(D argc, W **argv) {
    CHECK(argc == 1 && argv && argv[0], 70);
    control = RegisterServiceCtrlHandlerExW(NAME, handler, &status);
    CHECK(control && SetServiceStatus(control, &status), 71);
    CHECK(LsaOpenPolicy(0, &attributes, 0x811, &policy) == 0xc0000022u, 72);
    stop = CreateEventW(0, 1, 0, 0);
    CHECK(stop, 73);
    status.state = 4;
    status.accepted = 1;
    status.checkpoint = status.hint = 0;
    CHECK(SetServiceStatus(control, &status), 74);
    CHECK(!WaitForSingleObject(stop, 5000) && CloseHandle(stop), 76);
    void *guest = guest_sid(policy);
    CHECK(LsaAddAccountRights(policy, guest, &system_right, 1) == 0xc0000022u, 77);
    CHECK(!LsaClose(policy), 78);
    status.state = 1;
    status.checkpoint = status.hint = 0;
    CHECK(SetServiceStatus(control, &status), 79);
}
static Dispatch table[] = {{NAME, service_main}, {0, 0}};
void start(void) {
    CHECK(StartServiceCtrlDispatcherW(table) && phases == 2, 80);
    ExitProcess(0);
}
