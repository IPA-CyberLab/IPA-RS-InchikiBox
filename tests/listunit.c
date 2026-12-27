#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/listbuffer.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static struct {
    u64 left;
    ListData list;
    u64 right;
} guarded;
static u16 full[ListUnits];
static ListData *const b = &guarded.list;
static void verify(void) {
    CHECK(guarded.left == 0xabab && guarded.right == 0xdddd);
    unsigned total = 0;
    for (int i = 0; i < b->count; i++) {
        ListItem *it = b->items + i;
        CHECK(it->offset + it->length < b->used);
        CHECK(!b->text[it->offset + it->length]);
        total += it->length + 1;
        for (unsigned j = 0; j < it->length; j++)
            CHECK(list_text(b, i)[j] == it->data + j);
    }
    CHECK(total == b->used && b->count <= ListLimit);
    CHECK(b->reserved >= (unsigned)b->count && b->reserved <= ListLimit);
    CHECK(b->reserved_bytes >= total * 2 && b->reserved_bytes <= ListUnits * 2);
}
void boot(void) {
    guarded.left = 0xabab;
    guarded.right = 0xdddd;
    list_initialize(b);
    CHECK(list_reserve(b, 0, 64) == 0 && b->reserved_bytes == 64);
    CHECK(!list_insert(b, -1, 0, 0) && list_reserve(b, 0, 0) == 32);
    CHECK(list_reserve(b, 32, 160) == 33 && list_reserve(b, 32, 160) == 33);
    CHECK(list_reserve(b, ListLimit, 0) == -2 && list_reserve(b, 40, ~0ul) == -2);
    CHECK(list_reserve(b, ~0ul, 0) == -2 && list_reserve(b, 40, ListUnits * 2) == -2);
    CHECK(b->reserved == 33 && b->reserved_bytes == 162);
    CHECK(list_reserve(b, ListLimit - 1, ListUnits * 2 - 2) == ListLimit);
    verify();
    list_reset(b);
    CHECK(list_reserve(b, 0, 0) == 0 && !b->reserved_bytes);
    CHECK(list_rows(b, 1) == 1 && list_rows(b, 48) == 3);
    CHECK(list_insert(b, -2, 0, 0) == -1 && list_insert(b, 1, 0, 0) == -1 &&
          list_delete(b, 0) == -1);
    for (unsigned i = 0; i < ListUnits; ++i)
        full[i] = 1 + i;
    CHECK(list_insert(b, 0, full, ListUnits) == -2 && !b->count);
    CHECK(!list_insert(b, 0, full, ListUnits - 1));
    CHECK(list_reserve(b, 1, 1) == -2);
    b->items[0].data = 1;
    CHECK(list_insert(b, -1, 0, 0) == -2);
    verify();
    CHECK(!list_delete(b, 0));
    for (int i = 0; i < ListLimit; ++i) {
        int at = (i * 71) % (i + 1);
        CHECK(list_insert(b, at, full + i, i % 61) == at && !b->items[at].data &&
              !b->items[at].selected);
        b->items[at].data = i + 1;
        if (i % 11 == 0)
            verify();
    }
    CHECK(list_insert(b, 0, full, 4) == -2 && b->count == ListLimit);
    verify();
    CHECK(!list_choose(b, 1, 20, 1) && list_selected(b) == 20);
    CHECK(!list_choose(b, 5, 7, 0) && list_selected(b) == 17);
    CHECK(list_choose(b, -1, 8, 1) == -1 && list_choose(b, 13, ListLimit, 0) == -1);
    CHECK(list_selected(b) == 17);
    list_scroll(b, 3, ListLimit + 1);
    CHECK(b->top == ListLimit - 3);
    list_reveal(b, 3, 0);
    CHECK(!b->top);
    list_reveal(b, 3, 12);
    CHECK(b->top == 10);
    while (b->count) {
        int n = b->count;
        CHECK(list_delete(b, 137 % n) == n - 1);
        if (n % 9 == 0)
            verify();
    }
    verify();
    CHECK(!list_insert(b, -1, full, 10));
    b->items[0].data = 0xbaad;
    list_reset(b);
    CHECK(!b->used && !b->count && !list_insert(b, 0, 0, 0) && !b->items[0].data);
    verify();
    quit(0);
}
