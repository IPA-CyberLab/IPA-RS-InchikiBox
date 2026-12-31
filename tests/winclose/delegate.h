// Measure notifications through an actual guest COM delegate. Only report
// relative order, public HRESULTs and comparisons, never tokens or pointers.
#include "../winmemory/api.h"
API D GetCurrentThreadId(void);
typedef struct {
    long long value;
} Token;
typedef D (*Add)(Q, Q, Token *);
typedef D (*Remove)(Q, Token);
typedef struct {
    const Q *table;
    D refs, id, tid;
    Q sender;
} Listener;
static const Iid unknown = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Iid agile = {
    0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};
static const Iid closed = {
    0xf4637d4a, 0x0760, 0x5431, {0xbf, 0xc0, 0x24, 0xeb, 0x1d, 0x4f, 0x6c, 0x4f}};
static int equal(const Iid *a, const Iid *b) {
    for (D i = 0; i < 16; i++)
        if (((const Byte *)a)[i] != ((const Byte *)b)[i])
            return 0;
    return 1;
}
static D retain(Listener *l) {
    CHECK(l->refs && l->refs < 100, 26);
    return ++l->refs;
}
static D drop(Listener *l) {
    CHECK(l->refs > 1, 27);
    return --l->refs;
}
static D find(Listener *l, const Iid *id, Q *out) {
    if (!id || !out)
        return 0x80004003u;
    *out = 0;
    if (!equal(id, &unknown) && !equal(id, &agile) && !equal(id, &closed))
        return 0x80004002u;
    retain(l);
    *out = (Q)l;
    return 0;
}
