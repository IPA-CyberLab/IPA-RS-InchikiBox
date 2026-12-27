#include "../gvword/api.h"
void start(void) {
    begin();
    store(2, L"時刻", 6);
    size(Any);
    size(Any | Raw);
    get(Any, 4);
    get(Any, 6);
    get(Any | Raw, Big);
    get(4, Big);
    get(4 | Raw, Big);
    finish();
}
