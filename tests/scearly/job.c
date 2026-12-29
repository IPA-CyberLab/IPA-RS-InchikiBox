// The dispatcher must reject a return from ServiceMain without
// SERVICE_STOPPED even when the guest never registers a handler.
#include "../services/winsvc.h"
static void early(D argc, W **argv) {
    CHECK(argc == 1 && argv && argv[0] && !argv[1], 71);
    mark('!');
}
static Dispatch single[] = {{NAME, early}, {0, 0}};
static Dispatch group[] = {
    {L"S0", early}, {L"S1", early}, {L"S2", early}, {L"S3", early}, {0, 0}};
void start(void) {
    CHECK(!StartServiceCtrlDispatcherW(single) && GetLastError() == 1083, 72);
    StartServiceCtrlDispatcherW(group);
    ExitProcess(73);
}
