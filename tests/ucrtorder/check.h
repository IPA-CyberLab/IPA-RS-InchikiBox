// Variable strides include unaligned and multi-chunk elements. Comparators
// receive guest array addresses, including on a nested bsearch callback.
#include "functions.h"
static Byte storage[513 * 137 + 2];
static Byte *const base = storage + 1;
static struct {
    unsigned width, count;
    int desc;
    const void *key;
} ctx;
static D calls, nested;
static int plain(const void *x, const void *y) {
    return (int)*(const Byte *)x - *(const Byte *)y;
}
static int in_array(const void *p) {
    return (Q)p - (Q)base < ctx.width * ctx.count && ((Q)p - (Q)base) % ctx.width == 0;
}
static int compare(H p, const void *lhs, const void *rhs) {
    CHECK(p == &ctx && in_array(rhs), 10);
    CHECK(ctx.key ? lhs == ctx.key : in_array(lhs), 11);
    calls++;
    if (!nested) {
        static const Byte sorted[] = {8, 10, 22, 50, 60, 90, 110, 200, 230};
        Byte target = 110;
        CHECK(bsearch(&target, sorted, COUNT(sorted), 1, plain) == sorted + 6, 12);
        nested = 1;
    }
    return ctx.desc ? plain(rhs, lhs) : plain(lhs, rhs);
}
static void sort_records(unsigned count, unsigned width, int desc, int equal) {
    ctx.width = width;
    ctx.count = count;
    ctx.desc = desc;
    ctx.key = 0;
    Byte saved[137];
    storage[0] = 55;
    base[count * width] = 73;
    for (unsigned i = 0; i < count; ++i) {
        Byte id = (Byte)((i * 47 + 11) % count);
        Byte *item = base + i * width;
        item[0] = equal ? 37 : id;
        for (unsigned j = 1; j < width; ++j)
            item[j] = (Byte)(id + 13 * j);
        saved[i] = 0;
    }
    calls = nested = 0;
    *_errno() = 66;
    qsort_s(base, count, width, compare, &ctx);
    note(*_errno());
    note((calls > 0) == (count > 1));
    note(nested);
    note(storage[0]);
    note(base[count * width]);
    D hash = 0;
    for (unsigned i = 0; i < count; ++i) {
        Byte *item = base + i * width;
        Byte id = equal ? (Byte)(item[1] - 13) : item[0];
        CHECK(id < count && !saved[id], 13);
        saved[id] = 1;
        CHECK(item[0] == (equal ? 37 : desc ? count - i - 1 : i), 14);
        for (unsigned j = 1; j < width; ++j)
            CHECK(item[j] == (Byte)(id + 13 * j), 15);
        hash = hash * 73 + item[0];
    }
    note(hash);
    Byte key = equal ? 37 : (Byte)(count / 2);
    ctx.key = &key;
    Byte *result = bsearch_s(&key, base, count, width, compare, &ctx);
    note(result && *result == key && in_array(result));
    if (!equal)
        note(result == base + (desc ? count - 1 - count / 2 : count / 2) * width);
    key = 255;
    note(!bsearch_s(&key, base, count, width, compare, &ctx));
    note(*_errno());
}
void start(void) {
    sort_records(1, 1, 0, 0);
    sort_records(2, 3, 1, 0);
    sort_records(7, 7, 0, 0);
    sort_records(8, 13, 1, 0);
    sort_records(9, 32, 0, 0);
    sort_records(65, 513, 1, 0);
    sort_records(137, 9, 0, 1);
    Byte data[] = {71, 0, 63, 5, 201, 33, 42, 57, 128, 65, 99, 84, 53};
    qsort(data, COUNT(data), 1, plain);
    for (unsigned i = 0; i < COUNT(data); ++i) {
        note(data[i]);
        CHECK(bsearch(data + i, data, COUNT(data), 1, plain) == data + i, 16);
    }
    Byte missing = 80;
    note(!bsearch(&missing, data, COUNT(data), 1, plain));
    finish();
}
