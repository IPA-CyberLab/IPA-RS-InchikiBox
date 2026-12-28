#include "../msipkg/api.h"
API Q GetStdHandle(D);
static char out[512];
static D pos;
static void append(const char *s) {
    while (*s) {
        CHECK(pos < sizeof(out), 90);
        out[pos++] = *s++;
    }
}
static void number(D n) {
    char buf[12];
    unsigned i = sizeof(buf);
    buf[--i] = 0;
    do {
        buf[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    append(buf + i);
}
static void finish(D code) {
    D written = 0;
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 91);
    ExitProcess(code);
}
