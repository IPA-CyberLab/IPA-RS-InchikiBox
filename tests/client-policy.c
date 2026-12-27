// Runs only on a disposable comparison workstation. The browser is never
// started by seat or the PE runtime. Its current directory is a fresh,
// private profile tree, with ../sentinel belonging to the test harness.
#include "../src/seat_io.h"
#include "../src/harden.h"

enum {
    CreateRuleset = 444,
    AddRule = 445,
    RestrictSelf = 446,
    PathBeneath = 1,
    NetPort = 2,
    ConnectTcp = 2,
    BindTcp = 1,
    // FS_WRITE_FILE, REMOVE_DIR through REFER, and TRUNCATE.
    FileWrite = (1 << 1) | (1 << 14),
    TreeWrite = FileWrite | (0x3ff << 4)
};
static int path_rule(int set, const char *name, u64 rights) {
    int fd = call(OpenAt, -100, name, 0x200000 | Cloexec | NoFollow); // O_PATH
    if (fd < 3)
        return 0;
    struct __attribute__((packed)) {
        u64 rights;
        int fd;
    } path = {rights, fd};
    int ok = !call(AddRule, set, PathBeneath, &path);
    call(Close, fd, 0, 0);
    return ok;
}
static int internet_streams_only(void) {
    // Landlock ABI 4 restricts TCP ports but does not cover UDP. Leave
    // Unix sockets alone. Only accept normal stream sockets for IP.
    static const struct {
        u16 op;
        u8 yes, no;
        u32 arg;
    } filter[] = {{32, 0, 0, 4},        {21, 1, 0, Audit},  {6, 0, 0, 0x80000000},
                  {32, 0, 0, 0},        {21, 0, 7, Socket}, {32, 0, 0, 16},
                  {21, 1, 0, 2},        {21, 0, 4, 10},     {32, 0, 0, 24},
                  {84, 0, 0, 15},       {21, 1, 0, 1},      {6, 0, 0, 0x50001},
                  {6, 0, 0, 0x7fff0000}};
    const struct {
        u16 size;
        const void *program;
    } code = {sizeof filter / sizeof *filter, filter};
    return !call(Prctl, 22, 2, &code);
}
static void constrain(unsigned page, unsigned control) {
    u64 handled[] = {TreeWrite, BindTcp | ConnectTcp};
    u64 http[] = {ConnectTcp, page}, automation[] = {BindTcp, control};
    int set = call(CreateRuleset, handled, sizeof handled, 0);
    if (set < 3 || !path_rule(set, ".", TreeWrite) || !path_rule(set, "/dev/null", FileWrite) ||
        call(AddRule, set, NetPort, http) || call(AddRule, set, NetPort, automation) ||
        call(RestrictSelf, set, 0, 0) || call(Close, set, 0, 0) || !internet_streams_only())
        die("cannot restrict comparison client");
}
static unsigned port_number(const char *value) {
    unsigned n = 0;
    for (; *value; value++) {
        unsigned digit = *value - '0';
        if (digit > 9 || (n = 10 * n + digit) > 65535)
            return 0;
    }
    return n > 1023 ? n : 0;
}
static void verify_denials(void) {
    int fd = call(OpenAt, -100, "private", 1);
    if (fd < 3 || call(Close, fd, 0, 0) || call(OpenAt, -100, "../sentinel", 1) != -13)
        die("client write restrictions");
    if (call(Socket, 2, 2 | Cloexec, 0) != -1 || call(Socket, 10, 2 | Cloexec, 0) != -1)
        die("client datagram restrictions");
    fd = call(Socket, 2, 1 | Cloexec, 0);
    const u8 local[16] = {2, 0, 0, 1, 127, 0, 0, 1};
    if (fd < 3 || call(Connect, fd, local, sizeof local) != -13 ||
        call(Bind, fd, local, sizeof local) != -13 || call(Close, fd, 0, 0))
        die("client port restrictions");
}
void boot(long *args) {
    if (args[0] == 1) {
        if (port_number("1024") != 1024 || port_number("65535") != 65535 || port_number("65536") ||
            port_number("1023") || port_number("1234 ") || port_number("77777777777777") ||
            port_number(""))
            die("client port validation");
        quit(0);
    }
    if (args[0] != 4 ||
        (!equal((char *)args[2], "--verify") && !equal((char *)args[2], "--compare")))
        die("test client flags");
    unsigned page = port_number((char *)args[3]), control = port_number((char *)args[4]);
    if (!page || !control || page == control || !prepare_process() || !close_extra_files())
        die("test client isolation");
    if (call(CreateRuleset, 0, 0, 1) < 4)
        quit(77);
    constrain(page, control);
    verify_denials();
    if (equal((char *)args[2], "--verify"))
        quit(0);
    if (!call(GetEuid, 0, 0, 0))
        die("comparison client requires an unprivileged account");
    const char *argv[] = {"/usr/lib/firefox/firefox",
                          "--headless",
                          "--no-remote",
                          "--profile",
                          "profile",
                          "--marionette",
                          "about:blank",
                          0};
    call(Exec, argv[0], argv, args + args[0] + 2);
    die("comparison client not started");
}
