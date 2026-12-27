// All ports, files and threads belong to this PE. Packet keys and user
// pointers are opaque 64-bit values, never Linux handles or addresses.
#include "../exwrite/api.h"
typedef struct {
    Q key;
    Overlap *ov;
    Q status;
    U count;
} Entry;
_Static_assert(sizeof(Entry) == 32 && __builtin_offsetof(Entry, count) == 24, "OVERLAPPED_ENTRY");
API H CreateIoCompletionPort(H, H, Q, U);
API int PostQueuedCompletionStatus(H, U, Q, Overlap *);
API int GetQueuedCompletionStatus(H, U *, Q *, Overlap **, U);
API int GetQueuedCompletionStatusEx(H, Entry *, U, U *, U, int);
API int SetFileCompletionNotificationModes(H, unsigned char);
static H port;
static U size;
static Q key;
static Overlap *item;
static U removed;
static Entry entries[4];
#define Key 0x1122334455667788ull
#define Marker ((Overlap *)0x1888877773333ull)
static inline void wide(Q a) {
    note((U)a);
    note((U)(a >> 32));
}
static inline void new_port(U parallel) {
    port = CreateIoCompletionPort((H)~0ull, 0, 0, parallel);
    CHECK(port && port != (H)~0ull, 61);
}
static inline void attach(H target, Q cookie) {
    H h = CreateIoCompletionPort(target, port, cookie, 0);
    CHECK(h && (!port || h == port), 62);
    port = h;
}
static inline void open_port(void) {
    begin(1);
    attach(file, Key);
}
static inline void post(U count, Q cookie, Overlap *ov) {
    CHECK(PostQueuedCompletionStatus(port, count, cookie, ov), 63);
}
static inline void which(Overlap *ov) {
    if (ov == &put)
        note(1);
    else if (ov == &get)
        note(2);
    else if (!ov)
        note(0);
    else if (ov == Marker)
        note(3);
    else
        note(4);
}
static inline int take(U ms) {
    key = 0x8765;
    size = 0x5879;
    item = Marker;
    SetLastError(0x1122);
    int ok = GetQueuedCompletionStatus(port, &size, &key, &item, ms);
    U error = GetLastError();
    note(ok);
    note(error);
    which(item);
    if (ok || item) {
        note(size);
        wide(key);
    }
    return ok;
}
static inline void got(Overlap *ov) {
    CHECK(take(1800) && item == ov, 64);
    report(ov);
}
static inline int batch(U n, U ms, int alertable) {
    removed = 0x1234;
    SetLastError(0x3344);
    int ok = GetQueuedCompletionStatusEx(port, entries, n, &removed, ms, alertable);
    U error = GetLastError();
    note(ok);
    note(error);
    note(removed);
    if (ok) {
        CHECK(removed <= n && n <= 4, 65);
        for (U i = 0; i < removed; i++) {
            Entry *p = &entries[i];
            wide(p->key);
            which(p->ov);
            wide(p->status);
            note(p->count);
        }
    }
    return ok;
}
static inline void roundtrip(void) {
    put.offset = 2;
    issued(WriteFile(file, "ABCD", 4, 0, &put));
    got(&put);
    get.offset = 3;
    issued(ReadFile(file, data, 7, 0, &get));
    got(&get);
    for (U i = 0; i < 4; i++)
        note(data[i]);
    location();
}
static inline void close_port(void) {
    drop(port);
    done();
}
