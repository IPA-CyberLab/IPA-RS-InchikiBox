// Touch only private test descriptors and members of this test process
// family. Signal 0 only checks permissions and delivers no signal.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
#include "../src/localsockets.h"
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
static _Noreturn void local_transport(void) {
    int pair[2];
    CHECK(!local_stream(-1));
    CHECK(!call(Pipe2, pair, 0, 0) && local_stream(pair[0]) && local_stream(pair[1]));
    CHECK(close_extra_files() && local_sockets_only());
    CHECK(call(Socket, 2, 2, 0) == -1 && call(Socket, 10, 2, 0) == -1);
    CHECK(call(Socket, 16, 1, 0) == -1 && call(Socket, 17, 1, 0) == -1);
    CHECK(call(Socket, 0x100000002ul, 1, 0) == -1);
    CHECK(sys(PairCall, 10, 1, 0, (long)pair, 0) == -1);
    CHECK(call(LocalRecvMmsg, -1, 0, 0) == -1 && call(PidFdGetFd, -1, 0, 0) == -1);
    CHECK(call(RingSetup, 0, 0, 0) == -1 && call(RingEnter, -1, 0, 0) == -1 &&
          call(RingRegister, -1, 0, 0) == -1);
    CHECK(call(LocalBpf, -1, 0, 0) == -1 && call(LocalPtrace, -1, -1, 0) == -1);
    int local = call(Socket, 1, 1, 0);
    CHECK(local >= 3 && local_stream(local));
    sockets(pair);
    CHECK(local_stream(pair[0]) && local_stream(pair[1]));
    CHECK(call(LocalRecvMsg, pair[0], 0, 0) == -1);
    char byte = 'L';
    CHECK(call(Write, pair[0], &byte, 1) == 1);
    byte = 0;
    CHECK(call(Read, pair[1], &byte, 1) == 1 && byte == 'L');
    quit(0);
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
    u32 header[2] = {HostCapVersion, 0}, empty[6] = {0};
    CHECK(host_capabilities() == 0);
    restrict_syscalls();
    CHECK(call(HostCapGet, header, empty, 0) == -1);
    CHECK(call(HostCapSet, header, empty, 0) == -1);
    CHECK(!relinquish_capabilities());
    u64 limits[2];
    CHECK(sys(Limit, 0, 9, 0, (long)limits, 0) == -1);
    CHECK(sys(Limit, 0, 0, 0, (long)limits, 0) == -1);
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
    // A launch ticket belongs to the one sealed installer pipe. A new
    // guest request cannot mint credits, replay a slice, or move its expiry.
    Message ticket = {.op = NextInstallSlice, .a = 2, .value = StepBurst};
    CHECK(!next_install_slice(1, &ticket, 0));
    installer_only = 1;
    clients = 2;
    install_slices = 3;
    CHECK(!next_install_slice(1, &ticket, 0));
    issued_slice = 1;
    CHECK(!next_install_slice(0, &ticket, 0) && !next_install_slice(2, &ticket, 0));
    action_reads = 1;
    CHECK(!next_install_slice(1, &ticket, 0));
    action_reads = 0;
    CHECK(!next_install_slice(1, &ticket, InstallSeconds * 1000000000ul));
    ++ticket.n;
    CHECK(!next_install_slice(1, &ticket, 0));
    --ticket.n;
    ++ticket.value;
    CHECK(!next_install_slice(1, &ticket, 0));
    --ticket.value;
    ++ticket.a;
    CHECK(!next_install_slice(1, &ticket, 0));
    --ticket.a;
    CHECK(next_install_slice(1, &ticket, 0) && !next_install_slice(1, &ticket, 0));
    ++ticket.a;
    ticket.value += StepBurst;
    CHECK(next_install_slice(1, &ticket, InstallSeconds * 1000000000ul - 1));
    ++ticket.a;
    ticket.value += StepBurst;
    CHECK(!next_install_slice(1, &ticket, 0));
    installer_only = clients = issued_slice = install_slices = 0;
    ticket = (Message){.op = NextProgramSlice, .a = 2, .value = StepBurst};
    clients = 1;
    CHECK(!next_program_slice(0, &ticket, 0));
    program_slices = 2;
    program_issued = 1;
    CHECK(!next_program_slice(1, &ticket, 0));
    CHECK(!next_program_slice(0, &ticket, InstallSeconds * 1000000000ul));
    interactive = 1;
    CHECK(!next_program_slice(0, &ticket, 0));
    interactive = 0;
    ticket.n++;
    CHECK(!next_program_slice(0, &ticket, 0));
    ticket.n--;
    ticket.value++;
    CHECK(!next_program_slice(0, &ticket, 0));
    ticket.value--;
    CHECK(next_program_slice(0, &ticket, 0) && !next_program_slice(0, &ticket, 0));
    clients = 4;
    deferred.slot = 3;
    program_issued = 1;
    program_phase = ProgramLoading;
    CHECK(!next_program_slice(3, &ticket, 0));
    program_phase = ProgramRunning;
    CHECK(!next_program_slice(1, &ticket, 0) && !next_program_slice(2, &ticket, 0));
    CHECK(next_program_slice(3, &ticket, 0) && !next_program_slice(3, &ticket, 0));
    program_phase = ProgramIdle;
    program_issued = program_slices = deferred.slot = clients = 0;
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
#include "boundary-cache.h"
#include "boundary-zip.h"
// tests/rdp-check uses this static, dependency-free probe in place of the
// interpreter for one exec test. Never create a network endpoint.
static _Noreturn void inherited_policy(char **argv) {
    const char *expected[] = {"/proc/self/fd/8",
                              "--no-global-search-paths",
                              "--no-addons",
                              "--disable-proto=throw",
                              "--disallow-code-generation-from-strings",
                              "--max-old-space-size=48",
                              "rdp/certificate.cjs",
                              "boundary-check"};
    for (unsigned i = 0; i < sizeof expected / sizeof *expected; i++) {
        unsigned j = 0;
        while (argv[i][j] && argv[i][j] == expected[i][j])
            j++;
        CHECK(!argv[i][j] && !expected[i][j]);
    }
    u32 stat[64];
    for (int fd = 3; fd <= 29; fd++)
        CHECK(call(StatFd, fd, stat, 0) == -9);
    CHECK(call(Prctl, 39, 0, 0) == 1);
    CHECK(call(Socket, 2, 1, 0) == -1 && call(Socket, 10, 1, 0) == -1);
    CHECK(call(LocalRecvMsg, -1, 0, 0) == -1);
    CHECK(call(Socket, 1, 1, 0) == 3);
    quit(0);
}
static void environment_case(void) {
    char name[] = "program", arg[] = "argument";
    char first[] = "WORKER_EXAMPLE=sample", empty[] = "", last[] = "A=";
    u64 simulated[] = {2,         (u64)name, (u64)arg, 0,    (u64)first, (u64)empty,
                       (u64)last, 0,         6,        4096, 0,          0};
    CHECK(initial_page_size(simulated) == 4096);
    // Empty envp, an unrelated aux entry, and all supported page sizes.
    u64 stack[] = {1, (u64)name, 0, 0, 12, 1, 6, 0, 0, 0};
    CHECK(!initial_page_size(stack));
    stack[7] = 8192;
    CHECK(!initial_page_size(stack));
    for (unsigned step = 4096; step <= 65536; step *= 4) {
        stack[7] = step;
        CHECK(initial_page_size(stack) == step);
        u64 start = step - 1;
        CHECK(covered_host_pages(&start, 3 * step + 1, step) == 2 * step && start == step);
        start = step + 1;
        CHECK(!covered_host_pages(&start, 3 * step - 1, step) && start == 2 * step);
        start = 2 * step;
        CHECK(covered_host_pages(&start, 3 * step, step) == step && start == 2 * step);
    }
    stack[6] = 0;
    CHECK(!initial_page_size(stack));
    discard_host_environment(simulated);
    CHECK(simulated[0] == 2 && simulated[1] == (u64)name && simulated[2] == (u64)arg);
    CHECK(name[0] == 'p' && arg[0] == 'a');
    for (unsigned i = 3; i < 8; i++)
        CHECK(!simulated[i]);
    CHECK(simulated[8] == 6 && simulated[9] == 4096);
    for (unsigned i = 0; i < sizeof first; i++)
        CHECK(!first[i]);
    CHECK(!*empty && !last[0] && !last[1]);
    discard_host_environment(simulated);
    CHECK(simulated[8] == 6);
}
// This mode starts with two deliberately synthetic Linux variables.
// Inspect the storage after wiping, without reporting any values.
static _Noreturn void live_environment(u64 *args) {
    const char *mode = (const char *)args[2], *subject = (const char *)args[3];
    for (unsigned i = 0; i < sizeof "--startup"; i++)
        CHECK(mode[i] == "--startup"[i]);
    for (unsigned i = 0; i < sizeof "environment"; i++)
        CHECK(subject[i] == "environment"[i]);
    u64 *env = args + args[0] + 2;
    CHECK(env[0] && env[1] && !env[2]);
    volatile u8 *a = (volatile u8 *)env[0], *b = (volatile u8 *)env[1];
    unsigned la = 0, lb = 0;
    while (a[la])
        la++;
    while (b[lb])
        lb++;
    CHECK(la && lb);
    CHECK(initial_page_size(args));
    u64 aux = env[3];
    discard_host_environment(args);
    CHECK(!env[0] && !env[1] && !env[2] && env[3] == aux);
    for (unsigned i = 0; i <= la; i++)
        CHECK(!a[i]);
    for (unsigned i = 0; i <= lb; i++)
        CHECK(!b[i]);
    quit(0);
}
static void service_desktop_permissions(void) {
    service_client_package[0] = '{';
    CHECK(!background_service(1));
    workspace = 1;
    CHECK(!background_service(0) && background_service(1) && !background_service(2));
    CHECK(background_request(ScReport) && background_request(ReadImage) &&
          background_request(OpenEvent) && background_request(Signal));
    CHECK(!background_request(PublishWindow) && !background_request(RenderList) &&
          !background_request(Present) && !background_request(TrayRequest) &&
          !background_request(ClipEmpty) && !background_request(Key) &&
          !background_request(Input) && !background_request(Output) &&
          !background_request(NetSocket) && !background_request(OpenDisk) &&
          !background_request(Launch) && !background_request(~0u));
    CHECK(background_wait(CONTROL_WAIT) && background_wait(WAIT_SET_BASE + ThreadLimit - 1));
    CHECK(!background_wait(WAIT_SET_BASE + ThreadLimit) && !background_wait(WINDOW_WAIT) &&
          !background_wait(QUEUE_WAIT) && !background_wait(MSG_WAIT_BASE));
    service_client_package[0] = 0;
    CHECK(!background_service(1));
    workspace = 0;
}
void boot(u64 *args) {
    service_desktop_permissions();
    if (args[0] == 3)
        live_environment(args);
    environment_case();
    if (args[0] == 8)
        inherited_policy((char **)(args + 1));
    if (args[0] == 2) {
        const char *flag = (const char *)args[2];
        if (flag[0] == '-' && flag[1] == '-' && flag[2] == 'c')
            cache_descriptors(flag);
        if (flag[0] == '-' && flag[1] == '-' && flag[2] == 'z')
            zip_descriptors(flag);
        live_descriptors(flag);
    }
    CHECK(args[0] == 1);
    grants();
    int fds[2];
    sockets(fds);
    CHECK(prepare_process() && close_extra_files());
    CHECK(host_capabilities() == 0);
    CHECK(prepare_process() && host_capabilities() == 0);
    u8 stat[256];
    CHECK(call(StatFd, fds[0], stat, 0) == -9 && call(StatFd, fds[1], stat, 0) == -9);
    CHECK(!call(Prctl, 3, 0, 0) && call(Prctl, 39, 0, 0) == 1);
    u64 core[2] = {1, 1};
    CHECK(!sys(Limit, 0, 4, 0, (long)core, 0) && !core[0] && !core[1]);
    long owner = call(HostPid, 0, 0, 0);
    for (int mode = 0; mode < 4; mode++) {
        long pid = call(Clone, 17, 0, 0);
        CHECK(pid >= 0);
        if (!pid) {
            CHECK(host_capabilities() == 0);
            CHECK(cap_resource(0, 2) && cap_resource(0, 30));
            u64 inherited[2];
            CHECK(!sys(Limit, 0, 0, 0, (long)inherited, 0) && inherited[0] <= 2 &&
                  inherited[1] <= 2);
            CHECK(cap_resource(9, 32ul << 20) && cap_resource(9, 64ul << 20));
            CHECK(!sys(Limit, 0, 9, 0, (long)inherited, 0) && inherited[0] <= (32ul << 20) &&
                  inherited[1] <= (32ul << 20));
            // No allocation is touched. A mapping equal to the entire
            // address-space limit cannot fit alongside this test image.
            CHECK(sys(Map, 0, 32ul << 20, 0, 0x22, -1) == -12);
            CHECK(!bind_parent(owner + 1) && bind_parent(owner));
            if (mode == 3)
                local_transport();
            locked(mode);
        }
        int status;
        CHECK(call(Wait4, pid, &status, 0) == pid);
        if (status)
            quit(status & 127 ? 252 : status >> 8);
    }
    quit(0);
}
