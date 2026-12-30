// Addresses, including the comparison function and optional context,
// always refer to the current guest. Never retain a mapped page, heap
// descriptor, or host address across a nested guest callback.
typedef struct {
    u64 base, callback, context;
    u32 stride;
    int secure;
} CrtArray;
static u64 array_element(const CrtArray *a, unsigned index) {
    return a->base + (u64)index * a->stride;
}
static int array_compare(const CrtArray *a, u64 x, unsigned j) {
    u64 y = array_element(a, j);
    access_at(a->callback, arm ? 4 : 1, X);
    return (int)(a->secure ? call_guest4(a->callback, a->context, x, y, 0)
                           : call_guest4(a->callback, x, y, 0, 0));
}
static int array_order(const CrtArray *a, unsigned i, unsigned j) {
    return array_compare(a, array_element(a, i), j);
}
static void array_swap(const CrtArray *a, unsigned i, unsigned j) {
    if (i == j)
        return;
    u64 x = array_element(a, i), y = array_element(a, j);
    u8 left[256], right[256];
    for (unsigned pos = 0; pos < a->stride;) {
        unsigned n = a->stride - pos;
        if (n > sizeof left)
            n = sizeof left;
        copy_buffer(x + pos, left, n, R);
        copy_buffer(y + pos, right, n, R);
        copy_buffer(x + pos, right, n, W);
        copy_buffer(y + pos, left, n, W);
        pos += n;
    }
}
static void array_sift(const CrtArray *a, unsigned lo, unsigned n, unsigned root) {
    while (root < n / 2) {
        unsigned child = root * 2 + 1;
        if (child + 1 < n && array_order(a, lo + child, lo + child + 1) < 0)
            ++child;
        if (array_order(a, lo + root, lo + child) >= 0)
            break;
        array_swap(a, lo + root, lo + child);
        root = child;
    }
}
// Partition around an actual array element, recurse only into the
// smaller side, and bound pathological partitions by switching to a heap.
static void array_sort(const CrtArray *a, unsigned lo, unsigned n, unsigned depth) {
    while (n > 8) {
        if (!depth) {
            for (unsigned i = n / 2; i; --i)
                array_sift(a, lo, n, i - 1);
            while (n > 1) {
                array_swap(a, lo, lo + --n);
                array_sift(a, lo, n, 0);
            }
            return;
        }
        --depth;
        // The comparison function can observe the addresses (not just
        // the final order). Match the median and scan directions recorded
        // by our Win64 probes. Track the pivot when a swap moves it.
        unsigned last = lo + n - 1, pivot = lo + n / 2;
        if (array_order(a, lo, pivot) > 0)
            array_swap(a, lo, pivot);
        if (array_order(a, lo, last) > 0)
            array_swap(a, lo, last);
        if (array_order(a, pivot, last) > 0)
            array_swap(a, pivot, last);
        unsigned front = lo, back = last;
        for (;;) {
            do {
                ++front;
            } while (front <= last && (front == pivot || array_order(a, front, pivot) <= 0));
            do {
                --back;
            } while (back > pivot && array_order(a, back, pivot) > 0);
            if (front > back)
                break;
            array_swap(a, front, back);
            if (back == pivot)
                pivot = front;
        }
        // Equal elements at the cut need no further comparison. All
        // loops advance even for an inconsistent guest comparator.
        while (back > lo && (back == pivot || array_order(a, back, pivot) == 0))
            --back;
        unsigned left = back + 1 - lo, right = last + 1 - front;
        if (left < right) {
            array_sort(a, lo, left, depth);
            lo = front;
            n = right;
        } else {
            array_sort(a, front, right, depth);
            n = left;
        }
    }
    while (n > 1) {
        unsigned max = lo;
        for (unsigned i = lo + 1; i < lo + n; ++i)
            if (array_order(a, i, max) > 0)
                max = i;
        array_swap(a, max, lo + --n);
    }
}
static u64 crt_order_api(unsigned id, const u64 *args) {
    int legacy = services[id].module == Msvcrt;
    int search =
        id == Apibsearch || id == Apibsearch_s || id == ApiOldbsearch || id == ApiOldbsearch_s;
    int secure = services[id].arity == (unsigned)(search + 5);
    const u64 *v = args + search;
    u64 count = v[1], stride = v[2];
    if ((search && !args[0]) || (!v[0] && count) || !stride || !v[3]) {
        crt_bad_argument(legacy, 22);
        return 0;
    }
    if (!count)
        return 0;
    if (count > 131072 || stride > CrtScanBytes / count || v[0] > ~0ul - count * stride)
        fail("CRT array exceeds size limit", count);
    CrtArray a = {v[0], v[3], secure ? v[4] : 0, stride, secure};
    io_buffer(a.base, count * stride, R);
    if (search) {
        unsigned lo = 0, hi = count;
        while (lo < hi) {
            unsigned mid = lo + (hi - lo - 1) / 2;
            int sign = array_compare(&a, args[0], mid);
            if (sign == 0)
                return array_element(&a, mid);
            if (sign < 0)
                hi = mid;
            else
                lo = mid + 1;
        }
        return 0;
    }
    if (count > 1) {
        io_buffer(a.base, count * stride, W);
        unsigned depth = 0;
        for (u64 i = count; i > 1; i >>= 1)
            depth += 2;
        array_sort(&a, 0, count, depth);
    }
    return 0;
}
