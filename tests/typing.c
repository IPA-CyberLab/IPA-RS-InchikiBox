// The observer has only the public input and private row-stream pipes.
// Never issue a second input to a pane before receiving its first result.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/rows.h"
static u8 wire[RowLimit], rgb[2 * RowWidth * MaxHeight];
static u32 serial;
static void exact(int op, u8 *p, unsigned size) {
    while (size) {
        long n = call(op, op == Write, p, size);
        if (n == -4)
            continue;
        if (n <= 0)
            quit(20);
        p += n;
        size -= n;
    }
}
static unsigned receive(void) {
    exact(Read, wire, RowHeader);
    unsigned size = row_length(wire, ++serial, 0);
    if (size <= RowHeader)
        quit(21);
    exact(Read, wire + RowHeader, size - RowHeader);
    if (!apply_rows(rgb, wire, size, serial, 0))
        quit(22);
    return decode(wire + 12, 4);
}
static void pair(void) {
    unsigned first = receive();
    if (first == receive())
        quit(23);
}
void boot(void) {
    pair();
    for (unsigned i = 0; i < 960; i++) {
        const u16 a = u"日本語A"[i % 4], b = u"東京B。"[i % 4];
        u8 input[] = {0xc0, 0, a, a >> 8, 0xc1, 0, b, b >> 8};
        exact(Write, input, sizeof input);
        pair();
    }
    // F2 saves and notifies the other view, one document at a time.
    for (unsigned i = 0; i < 2; i++) {
        u8 save[] = {i, 0x71};
        exact(Write, save, sizeof save);
        pair();
    }
    u8 exit[] = {0, 27, 1, 27};
    exact(Write, exit, sizeof exit);
    quit(serial == 1926 ? 0 : 24);
}
