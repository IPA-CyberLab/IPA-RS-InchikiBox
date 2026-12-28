// Standard vector, a million lowercase 'a' bytes. Exercise the same
// freestanding implementation through uneven batches and a block at a time.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/sha256.h"
static _Noreturn void fail(const char *message, u64 value) {
    (void)message;
    (void)value;
    quit(254);
}
static u8 input[4097];
static void check(unsigned chunk) {
    static const char hex[] = "0123456789abcdef";
    static const char expected[] =
        "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0";
    Sha256 s;
    u8 output[32];
    sha256_begin(&s);
    for (unsigned left = 1000000; left;) {
        unsigned n = left < chunk ? left : chunk;
        sha256_feed(&s, input, n);
        sha256_feed(&s, input, 0);
        left -= n;
    }
    if (s.count != 1000000)
        quit(1);
    sha256_end(&s, output);
    for (unsigned i = 0; i < 32; ++i)
        if (hex[output[i] >> 4] != expected[2 * i] || hex[output[i] & 15] != expected[2 * i + 1])
            quit(2);
    for (unsigned i = 0; i < sizeof s; ++i)
        if (((const u8 *)&s)[i])
            quit(3);
}
void boot(void) {
    memset(input, 'a', sizeof input);
    check(1);
    check(64);
    check(sizeof input);
    quit(0);
}
