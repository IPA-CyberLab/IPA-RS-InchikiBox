// Compare a pre-existing reference with one acquired after parent Close.
// Never dereference pointers from a closed or zero-capacity reference.
#include "../winmemory/buffer.h"
static void copy(Q functions, Q m) {
    Q b = 0;
    D hr = CALL(functions, 6, Convert)(functions, m, &b);
    field(hr);
    field(!!b);
    field(b ? read(b, 6) : 0);
    field(b ? read(b, 7) : 0);
    Byte *p = 0;
    if (b) {
        Q a = query(b, &bytes);
        CHECK(!CALL(a, 3, Bytes)(a, &p), 18);
        release(a);
        release(b);
    }
    field(!!p);
}
static void run(Q mf, Q functions, D n, D keep) {
    Q m = create(mf, n), r = view(m);
    if (n)
        data(r, n)[n - 1] = 81;
    status(r);
    copy(functions, m);
    if (!keep) {
        field(close(r));
        release(r);
    }
    field(close(m));
    if (keep) {
        status(r);
        field(close(r));
        release(r);
    }
    Q later = view(m);
    status(later);
    copy(functions, m);
    field(close(later));
    release(later);
    release(m);
}
void start(void) {
    CHECK(!RoInitialize(1), 25);
    Q mf = factory(memory, LENGTH(memory), &memoryFactory);
    Q functions = factory(stream, LENGTH(stream), &statics);
    Q base = query(functions, &bufferFactory);
    release(base);
    run(mf, functions, 17, 1);
    run(mf, functions, 17, 0);
    run(mf, functions, 0, 1);
    release(functions);
    release(mf);
    RoUninitialize();
    finish(0);
}
