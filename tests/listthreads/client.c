// Two producers use disjoint storage and share one guest list. Check
// exactly-once delivery and LIFO order per producer after joining both.
#include "../msipkg/output.h"
typedef struct {
    Q first, second;
} Head;
typedef struct Entry {
    struct Entry *next;
    D index, issuer;
} Entry;
typedef D (*Start)(Q);
API Q CreateThread(void *, Q, Start, Q, D, D *);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
API void InitializeSListHead(Head *);
API Entry *InterlockedPushEntrySList(Head *, Entry *);
API Entry *InterlockedPopEntrySList(Head *);
API W QueryDepthSList(Head *);
enum { Batch = 128 };
__declspec(align(16)) static Head head;
__declspec(align(16)) static Entry records[2][Batch];
static D publish(Q issuer) {
    for (D i = 0; i < Batch; i++) {
        Entry *item = &records[issuer][i];
        item->index = i;
        item->issuer = (D)issuer;
        InterlockedPushEntrySList(&head, item);
    }
    return 42 + (D)issuer;
}
void start(void) {
    InitializeSListHead(&head);
    Q jobs[2];
    for (D i = 0; i < 2; i++) {
        jobs[i] = CreateThread(0, 0, publish, i, 0, 0);
        CHECK(jobs[i], 11);
    }
    for (D i = 0; i < 2; i++) {
        D status = 0;
        CHECK(WaitForSingleObject(jobs[i], 5000) == 0, 12);
        CHECK(GetExitCodeThread(jobs[i], &status) && status == 42 + i && CloseHandle(jobs[i]), 13);
    }
    D left[2] = {Batch, Batch};
    for (D remaining = 2 * Batch; remaining; remaining--) {
        CHECK(QueryDepthSList(&head) == remaining, 14);
        Entry *p = InterlockedPopEntrySList(&head);
        CHECK(p && p->issuer < 2 && left[p->issuer], 15);
        D expected = --left[p->issuer];
        CHECK(p == &records[p->issuer][expected] && p->index == expected, 16);
    }
    CHECK(!left[0] && !left[1] && !QueryDepthSList(&head) && !InterlockedPopEntrySList(&head), 17);
    append("slist producers=2 entries=256 remaining=0");
    finish(0);
}
