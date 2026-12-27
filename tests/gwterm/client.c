#include "../gvword/api.h"
void start(void) {
    begin();
    store(1, L"書庫", 4);
    size(Any);
    size(Any | Raw);
    get(Any, 0);
    get(Any | Zero, 3);
    get(Any | Zero, 4);
    get(Any | Zero, 5);
    get(Any | Zero, 6);
    get(Any | Zero, 8);
    get(Any, Big);
    finish();
}
