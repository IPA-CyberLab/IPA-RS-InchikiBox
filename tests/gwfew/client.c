#include "../gvword/api.h"
void start(void) {
    begin();
    store(7, L"東\0京", 6);
    size(Any);
    size(Any | Raw);
    get(Any, 0);
    get(Any | Zero, 5);
    get(Any | Zero, 6);
    get(Any | Zero, 7);
    get(Any | Zero, 8);
    get(Any | Zero, 10);
    get(Any, Big);
    finish();
}
