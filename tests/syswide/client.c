#include "../msipkg/output.h"
typedef struct {
    Q count;
    void *first;
} Head;
typedef struct Item {
    struct Item *next;
    Q data;
} Item;
API void InitializeSListHead(Head *);
API Item *InterlockedPushEntrySList(Head *, Item *);
API Item *InterlockedPushListSListEx(Head *, Item *, Item *, D);
API Item *InterlockedPopEntrySList(Head *);
API Item *InterlockedFlushSList(Head *);
API W QueryDepthSList(Head *);
__declspec(align(16)) static Head head;
__declspec(align(16)) static Item items[3];
// No address bits are emitted. Check the entire non-pointer word, even
// where a target may keep a sequence number in the high 16 bits.
static void state(D count, Item *first) {
    CHECK(QueryDepthSList(&head) == count && (W)head.count == count, 10);
    CHECK(((Q)head.first & ~(Q)15) == (Q)first, 11);
    if (pos)
        append("/");
    number((D)head.count);
    append(",");
    number((D)(head.count >> 32));
    append(",");
    number((D)(Q)head.first & 15);
}
void start(void) {
    InitializeSListHead(&head);
    state(0, 0);
    CHECK(!InterlockedPushEntrySList(&head, items), 1);
    state(1, items);
    items[1].next = items + 2;
    CHECK(InterlockedPushListSListEx(&head, items + 1, items + 2, 2) == items, 2);
    state(3, items + 1);
    CHECK(InterlockedPopEntrySList(&head) == items + 1, 3);
    state(2, items + 2);
    CHECK(InterlockedFlushSList(&head) == items + 2, 4);
    state(0, 0);
    for (D i = 0; i < 257; i++) {
        CHECK(!InterlockedPushEntrySList(&head, items), 5);
        CHECK(InterlockedPopEntrySList(&head) == items, 6);
    }
    state(0, 0);
    finish(0);
}
