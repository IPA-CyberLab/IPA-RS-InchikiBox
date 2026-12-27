#include "../gvword/api.h"
void start(void) {
    begin();
    blob(4, 4);
    get(0x10010, Big);
    get(0x20010, Big);
    get(0x30010, Big);
    get(0x40010, Big);
    get(0x80000010, Big);
    get(0x40000010, Big);
    get(0x8010, Big);
    get(Zero | 0x30010, Big);
    finish();
}
