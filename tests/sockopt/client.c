#include "../wsa/api.h"
API int getsockopt(S, int, int, void *, int *);
API int setsockopt(S, int, int, const void *, int);
API int listen(S, int);
API S accept(S, Addr *, int *);
enum { Level = 0xffff, Listening = 2, Exclusive = -5, Receive = 0x1002, Kind = 0x1008 };
static D read_option(S fd, int level, int name, int bytes, int code) {
    struct {
        D value;
        D pad;
    } data = {9999, 0xabcdef12};
    int n = sizeof(data.value);
    CHECK(!getsockopt(fd, level, name, &data, &n) && n == bytes && data.pad == 0xabcdef12, code);
    if (bytes == 1) {
        CHECK((data.value & ~255u) == (9999u & ~255u), code);
        return data.value & 255;
    }
    return data.value;
}
static D get(S fd, int level, int name, int code) {
    return read_option(fd, level, name, 4, code);
}
static void set(S fd, int level, int name, D value, int code) {
    CHECK(!setsockopt(fd, level, name, &value, 4), code);
}
static void single(void) {
    for (int family = 2; family <= 23; family += 21) {
        for (int kind = 1; kind <= 2; ++kind) {
            S fd = socket(family, kind, 0);
            CHECK(fd != BAD && get(fd, Level, Kind, 10) == (D)kind, 11);
            CHECK(get(fd, Level, Receive, 12), 13);
            if (family == 23) {
                CHECK(read_option(fd, 41, 27, kind == 1 ? 4 : 1, 14), 15);
                set(fd, 41, 27, 1, 16);
                CHECK(read_option(fd, 41, 27, kind == 1 ? 4 : 1, 17), 18);
            }
            set(fd, Level, Exclusive, 1, 19);
            CHECK(get(fd, Level, Exclusive, 20), 21);
            if (family == 2 && kind == 1) {
                Addr here = local(0);
                CHECK(!get(fd, Level, Listening, 22), 23);
                CHECK(!bind(fd, &here, sizeof here) && !listen(fd, 1), 24);
                CHECK(get(fd, Level, Listening, 25), 26);
            }
            CHECK(!closesocket(fd), 27);
        }
    }
}
static void private_checks(int kind) {
    S server = socket(2, kind, 0), sender = socket(2, kind, 0);
    CHECK(server != BAD && sender != BAD, 30);
    set(server, Level, Receive, 3, 31);
    set(server, Level, Exclusive, 1, 32);
    Addr dst = local(41772);
    CHECK(!bind(server, &dst, 16), 33);
    S conflict = socket(2, kind, 0);
    CHECK(conflict != BAD && bind(conflict, &dst, 16) == -1 && WSAGetLastError() == 10013, 34);
    CHECK(!closesocket(conflict), 35);
    D value = 0;
    CHECK(setsockopt(server, Level, Exclusive, &value, 4) == -1 && WSAGetLastError() == 10022, 36);
    CHECK(get(server, Level, Exclusive, 37) == 1, 38);
    if (kind == 1)
        CHECK(!listen(server, 1), 39);
    CHECK(!connect(sender, &dst, 16), 40);
    S peer = kind == 1 ? accept(server, 0, 0) : server;
    CHECK(peer != BAD && get(peer, Level, Receive, 41) == 3, 42);
    D on = 1;
    CHECK(!ioctlsocket(sender, 0x8004667e, &on) && !ioctlsocket(peer, 0x8004667e, &on), 43);
    char buffer[8];
    if (kind == 1) {
        CHECK(send(sender, "ABCDEF", 6, 0) == 3, 44);
        CHECK(send(sender, "D", 1, 0) == -1 && WSAGetLastError() == 10035, 45);
    } else {
        CHECK(send(sender, "LONG", 4, 0) == 4, 46);
        CHECK(recv(peer, buffer, 8, 0) == -1 && WSAGetLastError() == 10035, 47);
        CHECK(send(sender, "ABC", 3, 0) == 3, 48);
    }
    value = 2;
    CHECK(setsockopt(peer, Level, Receive, &value, 4) == -1 && WSAGetLastError() == 10055, 49);
    CHECK(get(peer, Level, Receive, 50) == 3, 51);
    set(peer, Level, Receive, 6, 52);
    CHECK(send(sender, "DEF", 3, 0) == 3, 53);
    int n = recv(peer, buffer, 8, 0);
    if (kind == 2) {
        CHECK(n == 3, 54);
        n += recv(peer, buffer + 3, 5, 0);
    }
    CHECK(n == 6, 55);
    for (int i = 0; i < 6; i++)
        CHECK(buffer[i] == 'A' + i, 56);
    value = 42;
    n = 3;
    CHECK(getsockopt(peer, Level, Kind, &value, &n) == -1 && WSAGetLastError() == 10014 &&
              value == 42 && n == 3,
          57);
    n = 4;
    CHECK(getsockopt(peer, Level, -99, &value, &n) == -1 && WSAGetLastError() == 10042 &&
              value == 42 && n == 4,
          58);
    CHECK(setsockopt(peer, Level, Kind, &value, 4) == -1 && WSAGetLastError() == 10042, 59);
    value = 4097;
    CHECK(setsockopt(peer, Level, Receive, &value, 4) == -1 && WSAGetLastError() == 10055, 60);
    CHECK(get(peer, Level, Receive, 61) == 6, 62);
    if (kind == 1)
        CHECK(!closesocket(peer), 63);
    CHECK(!closesocket(server) && !closesocket(sender), 64);
    CHECK(getsockopt(peer, Level, Kind, &value, &n) == -1 && WSAGetLastError() == 10038, 65);
    S v6 = socket(23, kind, 0);
    value = 0;
    CHECK(v6 != BAD && setsockopt(v6, 41, 27, &value, 4) == -1 && WSAGetLastError() == 10045, 66);
    CHECK(read_option(v6, 41, 27, kind == 1 ? 4 : 1, 67) && !closesocket(v6), 68);
}
// Observe one state in a fresh process. Preserve the exact Winsock
// error separately from our own layout and postcondition failures.
static D observe(int kind, unsigned state) {
    S fd = socket(23, kind, 0);
    CHECK(fd != BAD, 81);
    D one = 1;
    if (state == 1 || state == 3)
        if (setsockopt(fd, 41, 27, &one, 4))
            return 100000u + WSAGetLastError();
    if (state >= 2) {
        D loop[] = {23, 0, 0, 0, 0, htonl(1), 0};
        if (bind(fd, (const Addr *)loop, sizeof loop))
            return 200000u + WSAGetLastError();
    }
    struct {
        D option, sentinel;
    } out = {333, 0x76543210};
    int size = 4;
    int rc = getsockopt(fd, 41, 27, &out, &size);
    D reason = rc ? WSAGetLastError() : 0;
    CHECK(!closesocket(fd), 82);
    CHECK(out.sentinel == 0x76543210, 83);
    if (rc)
        return reason ? reason : 84;
    if (size != (kind == 1 ? 4 : 1))
        return 300000u + (D)size;
    if (kind == 2)
        return out.option == 0x101 ? 0 : out.option == 1 ? 88 : 89;
    return out.option == 1 ? 0 : out.option == 0 ? 85 : 86;
}
void start(void) {
    Data d;
    CHECK(!WSAStartup(0x202, &d), 1);
    const W *cmd = GetCommandLineW();
    unsigned i = 0;
    while (cmd[i])
        ++i;
    if (i >= 3 && cmd[i - 3] == ' ' && (cmd[i - 2] == 'T' || cmd[i - 2] == 'U') &&
        cmd[i - 1] >= '0' && cmd[i - 1] <= '3') {
        D result = observe(cmd[i - 2] == 'T' ? 1 : 2, cmd[i - 1] - '0');
        CHECK(!WSACleanup(), 87);
        ExitProcess(result);
    }
    single();
    if (i >= 2 && cmd[i - 2] == ' ' && cmd[i - 1] == 'P') {
        private_checks(1);
        private_checks(2);
    }
    CHECK(!WSACleanup(), 2);
    ExitProcess(0);
}
