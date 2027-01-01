// Only synthetic, unpublished product identifiers, including reference runs.
#include "api.h"
static D disk, n, m;
static W label[8], prompt[8];
static char tag[8], msg[8];
static void reset(void) {
    n = 8;
    m = 7;
    disk = 112233;
    label[0] = prompt[0] = 0x5555;
    tag[0] = msg[0] = '!';
}
static void report(D status) {
    if (pos)
        append(",");
    number(status);
    append(",");
    number(disk);
    append(",");
    number(n);
    append(",");
    number(m);
    append(",");
    number(label[0] == 0x5555 && prompt[0] == 0x5555 && tag[0] == '!' && msg[0] == '!');
    reset();
}
void start(void) {
    char id[39];
    narrow(id, unseen);
    reset();
    report(MsiSourceListEnumMediaDisksA(id, 0, Machine, Product, 0, &disk, tag, &n, msg, &m));
    report(
        MsiSourceListEnumMediaDisksW(unseen, 0, Machine, Product, 0, &disk, label, &n, prompt, &m));
    report(MsiSourceListEnumMediaDisksA(id, 0, Machine, Product, 0, 0, 0, 0, 0, 0));
    report(MsiSourceListEnumMediaDisksW(unseen, 0, Machine, Product, 0, &disk, 0, &n, 0, &m));
    report(MsiSourceListEnumMediaDisksA(id, 0, Machine, Product, 0, 0, tag, 0, msg, &m));
    report(MsiSourceListEnumMediaDisksW(unseen, 0, Machine, Product, 0, 0, label, &n, prompt, 0));
    report(MsiSourceListEnumMediaDisksA(id, 0, 0, Product, 0, &disk, tag, &n, msg, &m));
    report(
        MsiSourceListEnumMediaDisksW(unseen, 0, Machine, Network, 0, &disk, label, &n, prompt, &m));
    finish(0);
}
