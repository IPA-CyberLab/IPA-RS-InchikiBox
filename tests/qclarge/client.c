#include "../qcpost/api.h"
enum { Length = 12521 };
static unsigned char in[Length], out[Length];
void start(void) {
    open_port();
    for (U i = 0; i < Length; i++)
        out[i] = (unsigned char)(i * 17u + (i >> 3));
    issued(WriteFile(file, out, Length, 0, &put));
    got(&put);
    issued(ReadFile(file, in, Length, 0, &get));
    got(&get);
    U sum = 0;
    for (U i = 0; i < Length; i++) {
        CHECK(in[i] == out[i], 70);
        sum += in[i];
    }
    note(sum);
    location();
    close_port();
}
