#include "../gvword/api.h"
void start(void) {
    begin();
    store(2, L"", 0);
    size(Any);
    size(Any | Raw);
    get(Any, 0);
    get(Any, 2);
    get(Any | Raw, Big);
    get(4, Big);
    get(4 | Raw, Big);
    finish();
}
