#include "../gvword/api.h"
void start(void) {
    begin();
    store(7, L"猫", 2);
    size(Any);
    size(Any | Raw);
    get(Any, 0);
    get(Any | Zero, 1);
    get(Any | Zero, 2);
    get(Any | Zero, 3);
    get(Any | Zero, 4);
    get(Any | Zero, 6);
    get(Any, Big);
    finish();
}
