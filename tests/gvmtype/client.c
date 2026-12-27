#include "../gvword/api.h"
void start(void) {
    begin();
    store(7, L"青\0黄\0", 10);
    get(2, Big);
    get(4, Big);
    get(32, 10);
    get(Zero, 8);
    get(8, 10);
    size(32);
    finish();
}
