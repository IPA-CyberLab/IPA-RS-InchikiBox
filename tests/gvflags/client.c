#include "../gvword/api.h"
void start(void) {
    begin();
    blob(4, 4);
    get(128, Big);
    get(0x8000, Big);
    get(0x10000, Big);
    get(0x30000, Big);
    get(0x80000000, Big);
    get(4, Big);
    get(6, Big);
    get(0xffff | Raw, Big);
    finish();
}
