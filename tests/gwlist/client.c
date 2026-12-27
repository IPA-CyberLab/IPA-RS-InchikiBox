#include "../gvword/api.h"
void start(void) {
    begin();
    store(7, L"東\0京\0", 10);
    size(Any);
    size(Any | Raw);
    get(Any, 0);
    get(Any | Zero, 9);
    get(Any | Zero, 10);
    get(Any | Zero, 11);
    get(Any | Zero, 12);
    get(Any | Zero, 14);
    get(Any, Big);
    finish();
}
