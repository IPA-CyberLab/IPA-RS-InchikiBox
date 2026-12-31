// Worker-specific invariants. Exercise nested COM calls without requiring
// another OS to implement this worker's callback budget or dispatch policy.
#include "../winclose/delegate.h"
enum { Slots = 256 };
static Token tokens[Slots];
static Listener handlers[4];
static D events, mode;
static Q parent;
static void revoke(Q ref, Token token) {
    CHECK(!CALL(ref, 8, Remove)(ref, token), 33);
}
static D invoke(Listener *l, Q sender, Q args) {
    CHECK(!args && l->refs > 1 && l->tid == GetCurrentThreadId() && l->sender == sender, 34);
    D n = ~0u;
    CHECK(!CALL(sender, 6, Read)(sender, &n) && !n, 35);
    events++;
    if (mode && l->id == 0) {
        // Revoke a pending callback, then this in-flight callback.
        revoke(sender, tokens[1]);
        revoke(sender, tokens[0]);
        CHECK(!close(parent), 36);
        if (mode == 2) {
            // Relinquish the last external reference from inside Invoke.
            release(sender);
            CHECK(!CALL(sender, 6, Read)(sender, &n) && !n, 37);
        } else if (mode == 3) {
            // Retain the still-identifiable object from the final Release.
            CALL(sender, 1, Unary)(sender);
        }
    }
    return 0;
}
static const Q table[] = {(Q)find, (Q)retain, (Q)drop, (Q)invoke};
static Token add(Q ref, D id) {
    Listener *l = handlers + id;
    Token t = {0};
    CHECK(!CALL(ref, 7, Add)(ref, (Q)l, &t) && t.value, 38);
    return t;
}
static void cycle(Q mf, D which) {
    parent = create(mf, 17);
    Q sender = view(parent);
    data(sender, 17)[7] = 69;
    events = 0;
    mode = which;
    for (D i = 0; i < 4; i++) {
        Listener *l = handlers + i;
        l->table = table;
        l->refs = 1;
        l->tid = GetCurrentThreadId();
        l->id = i;
        l->sender = sender;
    }
    D count = mode ? 3 : Slots;
    for (D i = 0; i < count; i++)
        tokens[i] = add(sender, i % 4);
    if (!mode) {
        Token failed = {-1};
        D before = handlers[0].refs;
        CHECK(CALL(sender, 7, Add)(sender, (Q)handlers, &failed) == 0x8007000eu, 39);
        CHECK(!failed.value && handlers[0].refs == before, 40);
        Token old = tokens[0];
        revoke(sender, old);
        tokens[0] = add(sender, 0);
        CHECK(tokens[0].value != old.value, 41);
        revoke(sender, old);
        for (D j = 1; j < Slots; j += 2)
            revoke(sender, tokens[j]);
    }
    CHECK(!close(parent) && !events && data(sender, 17)[7] == 69, 42);
    if (mode == 3)
        release(sender);
    else
        CHECK(!close(sender), 45);
    CHECK(events == (mode ? 2 : Slots / 2), 43);
    if (mode != 2)
        release(sender);
    release(parent);
    for (D i = 0; i < 4; i++)
        CHECK(handlers[i].refs == 1, 44);
}
void start(void) {
    (void)field;
    (void)finish;
    CHECK(!RoInitialize(1), 25);
    Q mf = factory(memory, LENGTH(memory), &memoryFactory);
    cycle(mf, 0);
    for (D j = 0; j < 100; j++)
        cycle(mf, 1 + (j % 3));
    cycle(mf, 0);
    release(mf);
    RoUninitialize();
    ExitProcess(0);
}
