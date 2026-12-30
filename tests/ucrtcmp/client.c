// A separate record for observable call order and argument validation.
// Pointers are reduced to positions in this executable's private array.
#include "../ucrtorder/functions.h"
typedef void (*Handler)(const W *, const W *, const W *, D, Q);
API Handler _set_invalid_parameter_handler(Handler);
API Q _msize(H);
API H _expand(H, Q);
static D code, invalid, calls, sequence;
static Byte data[16] = {5, 2, 11, 8, 1, 15, 10, 4, 9, 6, 12, 7, 3, 13, 14, 0};
static Byte key;
static void observer(const W *exp, const W *function, const W *file, D line, Q reserved) {
    CHECK(!exp && !function && !file && !line && !reserved, 1);
    invalid++;
    code = *_errno();
}
static D position(const void *p) {
    if (p == &key)
        return 17;
    if ((Q)p - (Q)data < COUNT(data))
        return 1 + ((Q)p - (Q)data);
    return 18;
}
static int compare(const void *a, const void *b) {
    calls++;
    sequence = sequence * 131 + position(a) * 19 + position(b);
    return (int)*(const Byte *)a - *(const Byte *)b;
}
static int with_context(H p, const void *a, const void *b) {
    CHECK(p == &calls, 2);
    return compare(a, b);
}
static void reset(void) {
    invalid = code = calls = sequence = 0;
    *_errno() = 75;
}
static void inspect(D result) {
    note(result);
    note(invalid * 1000 + code);
    note(*_errno());
    note(calls);
    note(sequence);
}
static D index_of(H p) {
    return p ? position(p) : 0;
}
#define OBSERVE(expr)                                                                              \
    do {                                                                                           \
        reset();                                                                                   \
        inspect(expr);                                                                             \
    } while (0)
void start(void) {
    Handler prior = _set_invalid_parameter_handler(observer);
    reset();
    qsort(data, 5, 1, compare);
    inspect(data[4]);
    reset();
    qsort_s(data, 16, 1, with_context, &calls);
    inspect(data[15]);
    key = 0;
    OBSERVE(index_of(bsearch(&key, data, 16, 1, compare)));
    key = 10;
    OBSERVE(index_of(bsearch_s(&key, data, 16, 1, with_context, &calls)));
    key = 19;
    OBSERVE(index_of(bsearch(&key, data, 15, 1, compare)));
    reset();
    qsort(0, 0, 1, compare);
    inspect(0);
    reset();
    qsort(0, 1, 1, compare);
    inspect(0);
    reset();
    qsort(data, 1, 0, compare);
    inspect(0);
    reset();
    qsort(data, 1, 1, 0);
    inspect(0);
    reset();
    qsort_s(data, 3, 0, with_context, &calls);
    inspect(0);
    OBSERVE(index_of(bsearch(&key, 0, 0, 1, compare)));
    OBSERVE(index_of(bsearch(&key, 0, 3, 1, compare)));
    OBSERVE(index_of(bsearch(&key, data, 3, 0, compare)));
    OBSERVE(index_of(bsearch(&key, data, 3, 1, 0)));
    OBSERVE(index_of(bsearch_s(&key, data, 1, 0, with_context, &calls)));
    OBSERVE(_msize(0) == ~0ull);
    OBSERVE(!_expand(0, 16));
    _set_invalid_parameter_handler(prior);
    finish();
}
