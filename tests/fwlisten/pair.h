// Both PEs know the event and path names. Only the writer sees stdin,
// and only a reader that successfully opens the renamed file sees its data.
#include "../fdadd/api.h"
enum { Cycles = 12 };
static H turn;
typedef struct {
    U serial;
    unsigned char token[8];
} Card;
static Card card;
_Static_assert(sizeof(Card) == 12, "on-disk card");
static void begin_pair(void) {
    turn = CreateEventW(0, 0, 0, u"回付手順");
    CHECK(turn, 72);
}
