// Mirror both optional buffer pairs on each entry point for the same
// synthetic, unpublished code. Neither a user ID nor a drive is supplied.
#include "../msidiskinit/api.h"
static char product[39];
static void test(D wide, D missing) {
    D n = 7, m = 8, disk = 0x7777;
    W label[7] = {0x5555}, prompt[8] = {0x4444};
    char tag[7] = {'!'}, msg[8] = {'?'};
    D *ln = missing & 1 ? 0 : &n;
    D *pn = missing & 2 ? 0 : &m;
    D code = wide ? MsiSourceListEnumMediaDisksW(unseen, 0, Machine, Product, 0, &disk, label, ln,
                                                 prompt, pn)
                  : MsiSourceListEnumMediaDisksA(product, 0, Machine, Product, 0, &disk, tag, ln,
                                                 msg, pn);
    if (pos)
        append(",");
    number(code);
    append(",");
    number(n == 7 && m == 8 && disk == 0x7777 && label[0] == 0x5555 && prompt[0] == 0x4444 &&
           tag[0] == '!' && msg[0] == '?');
}
void start(void) {
    narrow(product, unseen);
    for (D wide = 0; wide < 2; wide++)
        for (D missing = 0; missing < 4; missing++)
            test(wide, missing);
    finish(0);
}
