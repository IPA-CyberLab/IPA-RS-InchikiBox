// Additional restriction for the trusted RDP host process and its descendants.
// The worker/broker allowlists are independent and much narrower.
enum {
    LocalPair = Audit == 0xc000003e ? 53 : 199,
    LocalFcntl = Audit == 0xc000003e ? 72 : 25,
    LocalRecvMsg = Audit == 0xc000003e ? 47 : 212,
    LocalRecvMmsg = Audit == 0xc000003e ? 299 : 243,
    LocalPtrace = Audit == 0xc000003e ? 101 : 117,
    LocalBpf = Audit == 0xc000003e ? 321 : 280,
    RingSetup = 425,
    RingEnter = 426,
    RingRegister = 427,
    PidFdGetFd = 438
};
static int local_stream(int fd) {
    u32 stat[64];
    if (call(StatFd, fd, stat, 0))
        return 0;
    unsigned type = stat[Audit == 0xc000003e ? 6 : 4] & 0170000;
    if (type != 0140000)
        return type == 0100000 || type == 0020000 || type == 0010000;
    // libuv can put a Unix socketpair on the standard streams.
    int domain = 0;
    unsigned n = sizeof domain;
    return !sys(GetSockOpt, fd, 1, 39, (long)&domain, (long)&n) && n == sizeof domain &&
           domain == 1;
}
static int local_sockets_only(void) {
    struct rule {
        u16 code;
        u8 yes, no;
        u32 value;
    };
    // Check arch before nr. Reject x32 including its older, untagged
    // 512..547 numbers. Only Linux LP64 little-endian ABIs are supported.
#define DENY(op)                                                                                   \
    {21, 0, 1, op}, {                                                                              \
        6, 0, 0, 0x50001                                                                           \
    }
    struct rule code[] = {{32, 0, 0, 4},
                          {21, 1, 0, Audit},
                          {6, 0, 0, 0},
                          {32, 0, 0, 0},
                          {53, 0, 1, 512},
                          {6, 0, 0, 0x50001},
                          DENY(RingSetup),
                          DENY(RingEnter),
                          DENY(RingRegister),
                          DENY(LocalBpf),
                          DENY(LocalPtrace),
                          DENY(PidFdGetFd),
                          // Reject descriptor import via SCM_RIGHTS. Byte streams use read.
                          DENY(LocalRecvMsg),
                          DENY(LocalRecvMmsg),
                          {21, 1, 0, Socket},
                          {21, 0, 3, LocalPair},
                          {32, 0, 0, 16}, // low word of the int domain
                          {21, 1, 0, 1},  // AF_UNIX
                          {6, 0, 0, 0x50001},
                          {6, 0, 0, 0x7fff0000}};
#undef DENY
    struct {
        u16 count;
        struct rule *code;
    } program = {sizeof code / sizeof *code, code};
    return call(Prctl, 39, 0, 0) == 1 && !call(Prctl, 22, 2, &program) &&
           call(Socket, 2, 1, 0) == -1 && call(Socket, 10, 1, 0) == -1 &&
           call(LocalPair, 2, 1, 0) == -1 && call(LocalRecvMsg, -1, 0, 0) == -1;
}
