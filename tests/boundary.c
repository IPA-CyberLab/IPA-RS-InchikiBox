// Touch only private test descriptors and members of this test process
// family. Signal 0 only checks permissions and delivers no signal.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
enum {
    PairCall = Audit == 0xc000003e ? 53 : 199,
    DuplicateCall = Audit == 0xc000003e ? 292 : 24,
    SignalCall = Audit == 0xc000003e ? 62 : 129,
    ShmCall = Audit == 0xc000003e ? 29 : 194,
    MemFileCall = Audit == 0xc000003e ? 319 : 279,
    QueueCall = Audit == 0xc000003e ? 71 : 187,
    ConnectCall = Audit == 0xc000003e ? 42 : 203,
    ExecCall = Audit == 0xc000003e ? 59 : 221
};
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static int rejecting;
static _Noreturn void fail(const char *s, u64 value) {
    if (rejecting && value == 0) {
        const char why[] = "unsafe stdio";
        unsigned i = 0;
        while (why[i] && s[i] == why[i])
            i++;
        if (!why[i] && !s[i])
            quit(0);
    }
    quit(254);
}
static void sockets(int *fds) {
    CHECK(!sys(PairCall, 1, 1 | 0x800, 0, (long)fds, 0));
}
static _Noreturn void locked(int mode) {
    int pair[2];
    sockets(pair);
    if (mode == 2) {
        CHECK(!call(DuplicateCall, pair[0], 0, 0));
        rejecting = 1;
        isolate(1, 0, 0);
        quit(253);
    }
    worker = mode;
    clients = 1;
    char byte = 'x';
    CHECK(call(Write, pair[1], &byte, 1) == 1);
    int pipe[2];
    CHECK(!call(Pipe2, pipe, 0, 0));
    channels[0].request[0] = replies[0] = pipe[0];
    channels[0].reply[1] = requests[1] = pipe[1];
    long pid = call(HostPid, 0, 0, 0), time[2];
    CHECK(pid > 0 && !call(SignalCall, pid, 0, 0));
    restrict_syscalls();
    CHECK(call(Read, pair[0], &byte, 1) == -1);
    CHECK(call(Write, pair[1], &byte, 1) == -1);
    CHECK(call(DuplicateCall, pair[0], 15, 0) == -1);
    CHECK(call(ConnectCall, -1, 0, 0) == -1);
    CHECK(call(Socket, 1, 1, 0) == -1);
    CHECK(call(UnmapHost, 0, 0, 0) == -1);
    CHECK(call(Socket, 10, 1, 0) == -1);
    CHECK(call(MemFileCall, 0, 0, 0) == -1);
    CHECK(call(ShmCall, 0, 0, 0) == -1);
    CHECK(call(QueueCall, -1, 2, 0) == -1);
    CHECK(call(SignalCall, pid, 0, 0) == -1);
    CHECK(call(ExecCall, "", 0, 0) == -1);
    CHECK(call(Prctl, 4, 1, 0) == -1);
    CHECK(call(CloseRange, 900, 999, 0) == -1);
    CHECK(call(Clock, 1, time, 0) == (worker ? -1 : 0));
    if (worker) {
        CHECK(call(Read, 0, &byte, 0) == -1);
        CHECK(call(Write, 1, &byte, 0) == -1);
        CHECK(call(Write, 2, &byte, 0) == -1);
        CHECK(call(Wait4, -1, 0, 1) == -1);
    }
    // The dedicated channel still carries bytes in each direction.
    CHECK(call(Write, pipe[1], &byte, 1) == 1);
    byte = 0;
    CHECK(call(Read, pipe[0], &byte, 1) == 1 && byte == 'x');
    quit(0);
}
static void grants(void) {
    Allowance a = {.left = StepBurst};
    CHECK(!renew(&a, 1, StepBurst, StepCredit, TotalSteps));
    CHECK(debit(&a, StepBurst) && !debit(&a, 1) && a.spent == StepBurst);
    interactive = 1;
    CHECK(!renew(&a, 2, StepBurst, StepCredit, TotalSteps));
    CHECK(renew(&a, 1, StepBurst, StepCredit, TotalSteps) && a.left == StepCredit);
    CHECK(!renew(&a, 1, StepBurst, StepCredit, TotalSteps));
    CHECK(!debit(&a, StepCredit + 1) && !debit(&a, ~0u) && a.spent == StepBurst);
    for (unsigned i = 2; i <= InputLimit; i++)
        CHECK(renew(&a, i, StepBurst, StepCredit, TotalSteps) && a.left <= StepBurst);
    CHECK(a.left == StepBurst && !renew(&a, InputLimit + 1, StepBurst, StepCredit, TotalSteps));
    a = (Allowance){.spent = TotalPipe - 15};
    CHECK(renew(&a, 1, PipeBurst, PipeCredit, TotalPipe) && a.left == 15);
    CHECK(!debit(&a, 16) && debit(&a, 15) && !renew(&a, 2, PipeBurst, PipeCredit, TotalPipe));
    interactive = 0;
}
#include "boundary-fds.h"
void boot(u64 *args) {
    if (args[0] == 2)
        live_descriptors((const char *)args[2]);
    CHECK(args[0] == 1);
    grants();
    int fds[2];
    sockets(fds);
    CHECK(prepare_process() && close_extra_files());
    u8 stat[256];
    CHECK(call(StatFd, fds[0], stat, 0) == -9 && call(StatFd, fds[1], stat, 0) == -9);
    CHECK(!call(Prctl, 3, 0, 0) && call(Prctl, 39, 0, 0) == 1);
    u64 core[2] = {1, 1};
    CHECK(!sys(Limit, 0, 4, 0, (long)core, 0) && !core[0] && !core[1]);
    long owner = call(HostPid, 0, 0, 0);
    for (int mode = 0; mode < 3; mode++) {
        long pid = call(Clone, 17, 0, 0);
        CHECK(pid >= 0);
        if (!pid) {
            CHECK(cap_resource(0, 2) && cap_resource(0, 30));
            u64 inherited[2];
            CHECK(!sys(Limit, 0, 0, 0, (long)inherited, 0) && inherited[0] <= 2 &&
                  inherited[1] <= 2);
            CHECK(!bind_parent(owner + 1) && bind_parent(owner));
            locked(mode);
        }
        int status;
        CHECK(call(Wait4, pid, &status, 0) == pid);
        if (status)
            quit(status & 127 ? 252 : status >> 8);
    }
    quit(0);
}
