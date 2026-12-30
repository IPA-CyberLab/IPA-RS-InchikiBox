// Only positions and values of elements within our own array.
#include "../ucrtorder/functions.h"
static Byte input[40] = {1, 2, 5, 8, 11, 15, 10, 4, 9, 6, 12, 7, 3, 13, 14, 0};
static D first[79], total, sequence;
static int compare(const void *a, const void *b) {
    D l = (Q)a - (Q)input, r = (Q)b - (Q)input;
    CHECK(l < COUNT(input) && r < COUNT(input), 1);
    D step = (l + 1) * 100 + (r + 1);
    sequence = sequence * 131 + step;
    if (total < COUNT(first))
        first[total] = step * 10000 + 100 * input[l] + input[r];
    ++total;
    return (int)input[l] - (int)input[r];
}
static int compare_ctx(H context, const void *a, const void *b) {
    CHECK(context == &total, 2);
    return compare(a, b);
}
static void run(D n, D kind) {
    for (D i = 0; i < n; i++)
        input[i] = kind == 0 ? (i * 29 + 3) % 31 : kind == 1 ? 1 : (n - i) % 4;
    total = sequence = 0;
    qsort(input, n, 1, compare);
    for (D i = 1; i < n; i++)
        CHECK(input[i - 1] <= input[i], 3);
    note(total);
    note(sequence);
}
void start(void) {
    qsort_s(input, 16, 1, compare_ctx, &total);
    for (D i = 0; i < 16; i++)
        CHECK(input[i] == i, 4);
    note(total);
    note(sequence);
    for (D i = 0; i < COUNT(first); i++)
        note(first[i]);
    run(8, 0);
    run(9, 0);
    run(10, 0);
    run(17, 0);
    run(31, 0);
    run(31, 1);
    run(32, 2);
    finish();
}
