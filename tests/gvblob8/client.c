#include "../gvword/api.h"
void start(void) {
    begin();
    blob(3, 8);
    size(24);
    get(8, Big);
    get(24, Big);
    get(72, Big);
    get(24 | Zero, Big);
    get(72 | Zero, Big);
    get(8 | 16 | 64, Big);
    finish();
}
