// Private language data is interpreted by this guest and never by Linux.
#include "../msipkg/output.h"
typedef struct {
    D code, flags;
    Q parent, address;
    D count;
    Q args[15];
} Record;
typedef struct {
    Q control, base;
    D *entry;
    Q frame, target;
    void *context;
    Q routine;
    const D *data;
    void *history;
    D scope;
#ifdef __aarch64__
    B unwound;
    Q *saved;
#endif
} Dispatcher;
_Static_assert(__builtin_offsetof(Dispatcher, data) == 56, "handler data offset");
extern void outer(D, D, D, const Q *);
extern void inner(void), language(void);
extern D outer_data, inner_data;
static volatile D order, count;
static volatile Q previous;
static const Q arg = 0x4321123456789098ull;
D check_language(Record *r, Q frame, void *context, Dispatcher *d) {
    CHECK(context && r && d && frame && frame == d->frame && d->context, 31);
    CHECK(r->code == 0xe0006afb && r->count == 1 && r->args[0] == arg && !(r->flags & 1), 32);
    CHECK(d->entry && d->routine == (Q)language && !d->scope, 33);
    CHECK(d->data == &inner_data || d->data == &outer_data, 34);
    D inner_frame = d->data == &inner_data;
    Q body = inner_frame ? (Q)inner : (Q)outer;
    CHECK(d->base + d->entry[0] == body && d->control >= body && d->control < body + 32, 35);
    CHECK(*d->data == (inner_frame ? 7 : 3), 36);
#ifdef __aarch64__
    CHECK(d->saved && !((Q)d->saved & 7), 37);
#endif
    if (inner_frame)
        previous = frame;
    else
        CHECK(previous && frame > previous, 38);
    order = order * 10 + *d->data;
    count++;
    return inner_frame; // ContinueSearch at inner, ContinueExecution at outer.
}
void start(void) {
    for (D i = 0; i < 2; ++i) {
        outer(0xe0006afb, 0, 1, &arg);
        CHECK(count == 2 * (i + 1), 39);
    }
    append("handlers=");
    number(count);
    append(" order=");
    number(order);
    finish(0);
}
