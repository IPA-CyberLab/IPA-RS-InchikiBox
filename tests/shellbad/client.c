#include "../shellpath/api.h"
static const Folder unknown = {0};
static const Folder computer = {
    0x0ac0837c, 0xbbf8, 0x452a, {0x85, 0x0d, 0x79, 0xd0, 0x8e, 0x66, 0x7c, 0xa7}};
static W text[261];
static char bytes[261];
static void known(const Folder *f) {
    W *p = (W *)1;
    note(SHGetKnownFolderPath(f, 0, 0, &p));
    note(p == 0);
    if (p && p != (W *)1)
        CoTaskMemFree(p);
}
static void bad(int id) {
    text[0] = text[1] = bytes[0] = bytes[1] = 0x51;
    note(SHGetFolderPathW(0, id, 0, 0, text));
    note(!text[0]);
    note(text[1] == 0x51);
    note(SHGetFolderPathA(0, id, 0, 0, bytes));
    note(!bytes[0]);
    note(bytes[1] == 0x51);
    text[0] = bytes[0] = 0x51;
    note(SHGetSpecialFolderPathW(0, text, id, 0) != 0);
    note(!text[0]);
    note(SHGetSpecialFolderPathA(0, bytes, id, 0) != 0);
    note(!bytes[0]);
}
void start(void) {
    known(&unknown);
    known(&computer);
    bad(0x7f);
    bad(17);
    done();
}
