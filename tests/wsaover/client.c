#include "../wsa/api.h"
typedef struct {
    D len, padding;
    char *ptr;
} Span;
_Static_assert(sizeof(Span) == 16 && __builtin_offsetof(Span, ptr) == 8, "WSABUF");
API S WSASocketW(int, int, int, const void *, D, D);
API S WSASocketA(int, int, int, const void *, D, D);
API int WSASend(S, Span *, D, D *, D, H, H);
API int WSASendTo(S, Span *, D, D *, D, const Addr *, int, H, H);
API int WSARecv(S, Span *, D, D *, D *, H, H);
API int WSARecvFrom(S, Span *, D, D *, D *, Addr *, int *, H, H);
API int listen(S, int);
API int shutdown(S, int);
API S accept(S, Addr *, int *);
API int setsockopt(S, int, int, const void *, int);
typedef struct {
    Addr a;
    D tail[3];
} IP;
static IP here(int family) {
    IP ip = {0};
    if (family == 2)
        ip.a = local(0);
    else {
        ip.a.family = 23;
        ip.tail[1] = htonl(1);
    }
    return ip;
}
typedef struct {
    S internal, bytes, offset;
    H event;
} Over;
_Static_assert(sizeof(Over) == 32, "WSAOVERLAPPED");
API int WSAGetOverlappedResult(S, Over *, D *, int, D *);
API H CreateIoCompletionPort(H, H, S, D);
API int GetQueuedCompletionStatus(H, D *, S *, Over **, D);
API int SetFileCompletionNotificationModes(H, B);
API int CancelIoEx(H, Over *);
API int ResetEvent(H);
API D GetLastError(void);
static const S key = 0xfeedfacedead1234ull;
static void take(H port, Over *op, D size, D error, D limit, D code) {
    D n = 178;
    S tag = 0;
    Over *block = (Over *)BAD;
    int ok = GetQueuedCompletionStatus(port, &n, &tag, &block, limit);
    CHECK((error ? !ok && GetLastError() == error : ok) && block == op, code);
    if (op)
        CHECK(tag == key && n == size, code + 1);
}
static void single(int family, int kind) {
    int size = family == 2 ? 16 : 28, length = size;
    S host = WSASocketW(family, kind, 0, 0, 0, 129);
    S client = socket(family, kind, 0);
    CHECK(host != BAD && client != BAD, 10);
    IP dst = here(family), src;
    CHECK(!bind(host, &dst.a, size) && !getsockname(host, &dst.a, &length), 11);
    CHECK(length == size && dst.a.port, 12);
    S peer = host;
    if (kind == 1) {
        CHECK(!listen(host, 1) && !connect(client, &dst.a, size), 13);
        peer = accept(host, 0, 0);
        CHECK(peer != BAD, 14);
    }
    Over rd = {0}, wr = {0};
    rd.event = CreateEventW(0, 1, 0, 0);
    wr.event = CreateEventW(0, 1, 0, 0);
    CHECK(rd.event && wr.event, 15);
    char buf[6] = ".....";
    Span a[] = {{1, 0, buf + 3}, {2, 0, buf}};
    D n = 121, flags = 0;
    int result = kind == 1 ? WSARecv(peer, a, 2, 0, &flags, &rd, 0)
                           : WSARecvFrom(peer, a, 2, 0, &flags, &src.a, &length, &rd, 0);
    CHECK(result == -1 && WSAGetLastError() == 997, 16);
    CHECK(WaitForSingleObject(rd.event, 0) == 258, 17);
    CHECK(!WSAGetOverlappedResult(peer, &rd, &n, 0, &flags) && WSAGetLastError() == 996, 18);
    // The provider has captured the array, not its target memory.
    a[0].ptr = buf + 4;
    a[1].len = 1;
    Span data[] = {{2, 0, "AB"}, {1, 0, "C"}};
    result = kind == 1 ? WSASend(client, data, 2, 0, 0, &wr, 0)
                       : WSASendTo(client, data, 2, 0, 0, &dst.a, size, &wr, 0);
    CHECK(!result || (result == -1 && WSAGetLastError() == 997), 19);
    CHECK(!WaitForSingleObject(wr.event, 2000) && !WaitForSingleObject(rd.event, 2000), 20);
    CHECK(WSAGetOverlappedResult(client, &wr, &n, 0, &flags) && n == 3, 21);
    n = 0;
    flags = 153;
    CHECK(WSAGetOverlappedResult(peer, &rd, &n, 1, &flags) && !flags && n && n <= 3, 22);
    if (kind == 1)
        while (n < 3) {
            int got = recv(peer, buf + n - 1, 3 - n, 0);
            CHECK(got > 0, 23);
            n += got;
        }
    else
        CHECK(n == 3 && length == size && src.a.port && src.a.family == family, 24);
    CHECK(buf[0] == 'B' && buf[1] == 'C' && buf[2] == '.' && buf[3] == 'A' && buf[4] == '.', 25);
    CHECK(CloseHandle(rd.event) && CloseHandle(wr.event), 26);
    H port = CreateIoCompletionPort((H)peer, 0, key, 1);
    CHECK(port, 27);
    Over block = {0};
    Span part = {1, 0, buf};
    flags = 0;
    CHECK(WSARecv(peer, &part, 1, 0, &flags, &block, 0) == -1 && WSAGetLastError() == 997, 28);
    take(port, 0, 0, 258, 0, 29);
    if (kind == 1)
        CHECK(send(client, "D", 1, 0) == 1, 31);
    else
        CHECK(sendto(client, "D", 1, 0, &dst.a, size) == 1, 32);
    take(port, &block, 1, 0, 2000, 33);
    CHECK(buf[0] == 'D' && !block.internal && block.bytes == 1, 35);
    Over cancelled = {0};
    CHECK(WSARecv(peer, &part, 1, 0, &flags, &cancelled, 0) == -1 && WSAGetLastError() == 997, 36);
    CHECK(CancelIoEx((H)peer, &cancelled), 37);
    take(port, &cancelled, 0, 995, 2000, 38);
    CHECK(CloseHandle(port) && !closesocket(client) && !closesocket(peer), 40);
    if (kind == 1)
        CHECK(!closesocket(host), 41);
}
static void private_checks(void) {
    S peer = socket(2, 2, 0), client = socket(2, 2, 0);
    Addr dst = local(41079);
    CHECK(!bind(peer, &dst, 16) && !connect(client, &dst, 16), 50);
    H port = CreateIoCompletionPort((H)peer, 0, key, 1);
    CHECK(port, 51);
    Over first = {0}, next = {0};
    char buffer[] = "+++";
    Span p = {1, 0, buffer}, q = {1, 0, buffer + 1};
    D flags = 0, n = 999, on = 1;
    CHECK(!ioctlsocket(peer, 0x8004667e, &on), 52);
    CHECK(WSARecv(peer, &p, 1, &n, &flags, &first, 0) == -1 && WSAGetLastError() == 997, 53);
    CHECK(WSARecv(peer, &q, 1, 0, &flags, &first, 0) == -1 && WSAGetLastError() == 10022, 54);
    CHECK(WSARecv(peer, &q, 1, 0, &flags, &next, 0) == -1 && WSAGetLastError() == 997, 55);
    CHECK(send(client, "E", 1, 0) == 1 && send(client, "F", 1, 0) == 1, 56);
    take(port, &first, 1, 0, 0, 57);
    take(port, &next, 1, 0, 0, 59);
    CHECK(buffer[0] == 'E' && buffer[1] == 'F' && n == 999, 61);
    first.event = CreateEventW(0, 1, 1, 0);
    CHECK(first.event, 62);
    H ev = first.event;
    first.event = (H)((S)ev | 1);
    CHECK(WSARecv(peer, &p, 1, 0, &flags, &first, 0) == -1 && WSAGetLastError() == 997, 63);
    CHECK(WaitForSingleObject(ev, 0) == 258 && send(client, "XY", 2, 0) == 2, 64);
    CHECK(!WaitForSingleObject(ev, 0), 65);
    CHECK(!WSAGetOverlappedResult(peer, &first, &n, 0, &flags) && WSAGetLastError() == 10040, 66);
    CHECK(n == 1 && buffer[0] == 'X' && buffer[1] == 'F', 67);
    take(port, 0, 0, 258, 0, 68);
    CHECK(CloseHandle(ev), 70);
    CHECK(SetFileCompletionNotificationModes((H)peer, 1), 71);
    CHECK(send(client, "G", 1, 0) == 1, 72);
    CHECK(!WSARecv(peer, &p, 1, &n, &flags, &next, 0) && n == 1 && buffer[0] == 'G', 73);
    take(port, 0, 0, 258, 0, 74);
    CHECK(WSARecv(peer, &p, 1, 0, &flags, &next, 0) == -1 && WSAGetLastError() == 997, 76);
    CHECK(!closesocket(peer), 77);
    S fresh = socket(2, 2, 0);
    CHECK(fresh != peer && !bind(fresh, &dst, 16), 78);
    take(port, &next, 0, 995, 0, 79);
    CHECK(WaitForSingleObject((H)fresh, 0) == 258, 81);
    CHECK(!closesocket(fresh) && CloseHandle(port), 82);
    S plain = WSASocketW(2, 2, 17, 0, 0, 0);
    CHECK(plain != BAD && !CreateIoCompletionPort((H)plain, 0, key, 1) && GetLastError() == 87, 83);
    CHECK(WSARecv(plain, &p, 1, 0, &flags, &next, 0) == -1 && WSAGetLastError() == 10045, 84);
    CHECK(!closesocket(plain) && !closesocket(client), 85);
}
void start(void) {
    Data d;
    CHECK(!WSAStartup(0x202, &d), 1);
    for (int family = 2; family <= 23; family += 21)
        for (int kind = 1; kind <= 2; ++kind)
            single(family, kind);
    const W *cmd = GetCommandLineW();
    unsigned i = 0;
    while (cmd[i])
        ++i;
    if (i >= 2 && cmd[i - 2] == ' ' && cmd[i - 1] == 'P')
        private_checks();
    CHECK(!WSACleanup(), 2);
    ExitProcess(0);
}
