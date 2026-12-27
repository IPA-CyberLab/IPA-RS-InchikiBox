#include "../gvword/api.h"
void start(void) {
    begin();
    blob(11, 8);
    size(64);
    get(64, 8);
    get(72, Big);
    get(72, 4);
    get(Zero | 16, Big);
    get(0, 9);
    get(24, Big);
    finish();
}
