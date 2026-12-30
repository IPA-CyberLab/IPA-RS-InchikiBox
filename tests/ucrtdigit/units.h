// Synthetic UTF-16 inputs. Record the number and terminating position
// together, including for punctuation and unpaired surrogate controls.
#include "../ucrtdll/api.h"
API D wcstoul(const W *, W **, int);
static void test(W x, W y, int base) {
    W input[] = {x, y, '!', 0};
    W *end = 0;
    D n = wcstoul(input, &end, base);
    note(n + 1000u * (D)(end - input));
}
void start(void) {
    static const W zero[] = {'0',    0x0660, 0x06f0, 0x07c0, 0x0966, 0x09e6, 0x0a66, 0x0ae6,
                             0x0b66, 0x0be6, 0x0c66, 0x0ce6, 0x0d66, 0x0de6, 0x0e50, 0x0ed0,
                             0x0f20, 0x1040, 0x1090, 0x17e0, 0x1810, 0x1946, 0x19d0, 0x1a80,
                             0x1a90, 0x1b50, 0x1bb0, 0x1c40, 0x1c50, 0xa620, 0xa8d0, 0xa900,
                             0xa9d0, 0xa9f0, 0xaa50, 0xabf0, 0xff10};
    for (D i = 0; i < COUNT(zero); ++i)
        test(zero[i] + 4, zero[i] + 8, 10);
    static const W separators[] = {8,      9,      10,     11,     12,     13,     14,     0x1c,
                                   0x1f,   32,     0x7f,   0x85,   0xa0,   0x1680, 0x180e, 0x2000,
                                   0x2001, 0x2002, 0x2003, 0x2004, 0x2005, 0x2006, 0x2007, 0x2008,
                                   0x2009, 0x200a, 0x200b, 0x2028, 0x2029, 0x202f, 0x205f, 0x2060,
                                   0x3000, 0x3001, 0x3007, 0xd800, 0xdc00, 0xfeff, 0xff0b, 0xff0d};
    for (D i = 0; i < COUNT(separators); ++i)
        test(separators[i], '7', 10);
    test(0xff10, 0xff18, 0);
    test(0x0660, '9', 0);
    test(0x3007, '8', 0);
    test(0x4e00, 0x4e8c, 10);
    test(0x2460, '2', 10);
    test(0xff11, 0xff46, 16);
    test(0x0967, 'f', 16);
    test(0xff10, 'x', 16);
    test(0xff10, 'a', 16);
    test(0x2212, '2', 10);
    finish();
}
