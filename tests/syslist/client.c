// All addresses and list entries are private. Only counts and equalities
// are reported, not the host or guest addresses or pointer masks.
#include "../msipkg/output.h"
typedef struct {
    Q count, next;
} Head;
typedef struct Item {
    struct Item *next;
    Q id;
} Item;
API void InitializeSListHead(Head *);
API Item *InterlockedPushEntrySList(Head *, Item *);
API Item *InterlockedPushListSListEx(Head *, Item *, Item *, D);
API Item *InterlockedPopEntrySList(Head *);
API Item *InterlockedFlushSList(Head *);
API W QueryDepthSList(Head *);
API Q EncodePointer(Q);
API Q DecodePointer(Q);
API int IsDebuggerPresent(void);
API Q GetModuleHandleW(const W *);
API Q RtlPcToFileHeader(Q, Q *);
__declspec(align(16)) static Head head;
__declspec(align(16)) static Item items[3];
static void state(const char *tag, D depth, Item *first) {
    CHECK(QueryDepthSList(&head) == depth, 20);
    append(tag);
    number((D)(head.count >> 16));
    append(",");
    number((head.count & 65535) == depth);
    append(",");
    number((head.next & ~(Q)15) == (Q)first);
    append(",");
    number((D)head.next & 15);
}
void start(void) {
    if (private_profile()) {
        InitializeSListHead((Head *)((B *)&head + 1));
        ExitProcess(99);
    }
    Q image = GetModuleHandleW(0), got = 0;
    CHECK(image && RtlPcToFileHeader((Q)&start, &got) == image && got == image, 10);
    CHECK(RtlPcToFileHeader((Q)items, &got) == image && got == image, 11);
    got = 47;
    CHECK(!RtlPcToFileHeader((Q)&image, &got), 12);
    append("outside=");
    number(got == 0 ? 0 : got == 47 ? 1 : 2);
    append(" debug=");
    number(!!IsDebuggerPresent());
    Q a = EncodePointer((Q)&start);
    CHECK(DecodePointer(a) == (Q)&start && EncodePointer((Q)&start) == a, 13);
    CHECK(DecodePointer(EncodePointer(0)) == 0 && DecodePointer(EncodePointer(~(Q)0)) == ~(Q)0, 14);
    InitializeSListHead(&head);
    CHECK(!InterlockedFlushSList(&head) && !InterlockedPopEntrySList(&head), 21);
    state(" empty=", 0, 0);
    CHECK(!InterlockedPushEntrySList(&head, items) && !items[0].next, 22);
    state(" one=", 1, items);
    items[1].next = items + 2;
    CHECK(InterlockedPushListSListEx(&head, items + 1, items + 2, 2) == items, 23);
    CHECK(items[2].next == items, 24);
    state(" three=", 3, items + 1);
    CHECK(InterlockedPopEntrySList(&head) == items + 1, 25);
    state(" pop=", 2, items + 2);
    CHECK(InterlockedFlushSList(&head) == items + 2 && items[2].next == items && !items[0].next,
          26);
    state(" flush=", 0, 0);
    CHECK(!InterlockedPushEntrySList(&head, items + 2) && !items[2].next, 27);
    CHECK(InterlockedPushEntrySList(&head, items) == items + 2 && items[0].next == items + 2, 28);
    CHECK(InterlockedPopEntrySList(&head) == items && InterlockedPopEntrySList(&head) == items + 2,
          29);
    state(" last=", 0, 0);
    finish(0);
}
