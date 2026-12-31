#include "delegate.h"
static D order, seen, valid, empty, same_thread, match, held;
static D invoke(Listener *l, Q sender, Q args) {
    D bit = 1u << l->id;
    CHECK(order < 100000000, 28);
    order = order * 10 + l->id;
    seen |= bit;
    if (!args)
        empty |= bit;
    if (GetCurrentThreadId() == l->tid)
        same_thread |= bit;
    if (l->sender == sender)
        match |= bit;
    if (l->refs > 1)
        held |= bit;
    if (sender) {
        D n = 0;
        if (!CALL(sender, 6, Read)(sender, &n) && n == 17 && data(sender, n)[7] == 69)
            valid |= bit;
    }
    return 0;
}
static const Q table[] = {(Q)find, (Q)retain, (Q)drop, (Q)invoke};
static Listener clients[8];
static Token listen(Q sender, D id) {
    Listener *l = clients + id;
    CHECK(!l->refs, 29);
    l->table = table;
    l->refs = 1;
    l->id = id;
    l->sender = sender;
    l->tid = GetCurrentThreadId();
    Token token = {0};
    D hr = CALL(sender, 7, Add)(sender, (Q)l, &token);
    CHECK(!hr, 30);
    return token;
}
static D subscribed(void) {
    D bits = 0;
    for (D j = 1; j < 8; j++)
        if (clients[j].refs > 1)
            bits |= 1u << j;
    return bits;
}
static D remove_listener(Q p, Token token) {
    return CALL(p, 8, Remove)(p, token);
}
static void parent_first(Q mf) {
    Q m = create(mf, 17), a = view(m), b = view(m);
    data(a, 17)[7] = 69;
    Token one = listen(a, 1), two = listen(a, 2);
    listen(b, 3);
    field(one.value != two.value);
    field(subscribed());
    field(remove_listener(a, two));
    field(subscribed());
    field(remove_listener(a, two));
    field(remove_listener(b, (Token){0}));
    Token four = listen(a, 4);
    field(one.value != four.value);
    field(close(m));
    field(order);
    field(subscribed());
    field(close(m));
    field(order);
    field(remove_listener(a, one));
    field(close(a));
    field(close(b));
    release(a);
    release(b);
    release(m);
    field(order);
    field(subscribed());
}
static void child_first(Q mf) {
    Q m = create(mf, 17), a = view(m);
    data(a, 17)[7] = 69;
    Token t = listen(a, 5);
    field(close(a));
    field(order);
    field(subscribed());
    field(close(m));
    field(order);
    field(remove_listener(a, t));
    release(a);
    release(m);
    field(subscribed());
}
static void release_first(Q mf) {
    Q m = create(mf, 17), a = view(m);
    data(a, 17)[7] = 69;
    listen(a, 6);
    release(m);
    field(order);
    field(subscribed());
    field(close(a));
    release(a);
    field(subscribed());
    m = create(mf, 17);
    a = view(m);
    data(a, 17)[7] = 69;
    listen(a, 7);
    release(a);
    field(subscribed());
    field(close(m));
    release(m);
    field(order);
    field(subscribed());
}
void start(void) {
    CHECK(!RoInitialize(1), 25);
    Q mf = factory(memory, LENGTH(memory), &memoryFactory);
    parent_first(mf);
    child_first(mf);
    release_first(mf);
    field(seen);
    field(valid);
    field(empty);
    field(same_thread);
    field(match);
    field(held);
    release(mf);
    RoUninitialize();
    finish(0);
}
