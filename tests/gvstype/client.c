#include "../gvword/api.h"
void start(void) {
    begin();
    store(1, L"三月", 6);
    get(2, 6);
    get(4, Big);
    get(4 | Raw, Big);
    get(Zero | 8, 6);
    get(32, 6);
    get(2, 5);
    size(4);
    finish();
}
