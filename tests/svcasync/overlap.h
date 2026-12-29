// Exercise an actual queued connect, cancel, fresh connect and IOCP byte stream.
typedef unsigned long long Q;
typedef struct {
    Q status, bytes, offset;
    H event;
} Overlap;
typedef struct {
    Q key;
    Overlap *ov;
    Q status;
    D bytes;
} Entry;
_Static_assert(sizeof(Overlap) == 32 && sizeof(Entry) == 32, "completion ABI");
API H CreateIoCompletionPort(H, H, Q, D);
API int GetQueuedCompletionStatus(H, D *, Q *, Overlap **, D);
API int GetQueuedCompletionStatusEx(H, Entry *, D, D *, D, int);
API int CancelIoEx(H, Overlap *);
static H port, endpoint;
static Overlap action;
#define PORT_KEY 0x12344321f2e3d4c5ull
static D complete(int submitted, D limit) {
    CHECK(submitted || GetLastError() == 997, 71);
    Entry e;
    D count;
    CHECK(GetQueuedCompletionStatusEx(port, &e, 1, &count, 4000, 0) && count == 1, 72);
    CHECK(e.key == PORT_KEY && e.ov == &action && !e.status && !action.status &&
          e.bytes == action.bytes && e.bytes <= limit, 73);
    return e.bytes;
}
static void begin(void) {
    action = (Overlap){0};
    CHECK(!ConnectNamedPipe(endpoint, &action) && GetLastError() == 997, 74);
}
static void listen_local(void) {
    endpoint = CreateNamedPipeW(LOCAL_PATH, 0x40080003, 8, 1, 64, 64, 500, 0);
    CHECK(endpoint != BAD && GetFileType(endpoint) == 3, 75);
    port = CreateIoCompletionPort(BAD, 0, 0, 1);
    CHECK(port && CreateIoCompletionPort(endpoint, port, PORT_KEY, 0) == port, 76);
    begin();
    CHECK(CancelIoEx(endpoint, &action), 77);
    Q key;
    D got;
    Overlap *item;
    CHECK(!GetQueuedCompletionStatus(port, &got, &key, &item, 4000) &&
          GetLastError() == 995 && key == PORT_KEY && item == &action && !got, 78);
    CHECK(!CancelIoEx(endpoint, &action) && GetLastError() == 1168, 79);
    mark('A');
    begin(); // controller is still behind the service start barrier
    mark('L');
}
static D transfer_part(int write, unsigned char *p, D n) {
    action = (Overlap){0};
    int immediate = write ? WriteFile(endpoint, p, n, 0, &action)
                          : ReadFile(endpoint, p, n, 0, &action);
    D done = complete(immediate, n);
    CHECK(done, 80);
    return done;
}
static void handle_local(void) {
    CHECK(!complete(1, 0), 81);
    D client = 0;
    CHECK(GetNamedPipeClientProcessId(endpoint, &client) && client &&
          client != GetCurrentProcessId(), 82);
    unsigned char bytes[16];
    for (D i = 0; i < 16;)
        i += transfer_part(0, bytes + i, 16 - i);
    for (D i = 0; i < 8; ++i) {
        unsigned char last = bytes[15 - i];
        bytes[15 - i] = bytes[i];
        bytes[i] = last;
    }
    CHECK(transfer_part(1, (unsigned char *)&client, 4) == 4, 83);
    CHECK(transfer_part(1, bytes, 16) == 16, 84);
    CHECK(transfer_part(0, bytes, 1) == 1 && bytes[0] == '7', 85);
    CHECK(DisconnectNamedPipe(endpoint) && CloseHandle(endpoint) && CloseHandle(port), 86);
}
