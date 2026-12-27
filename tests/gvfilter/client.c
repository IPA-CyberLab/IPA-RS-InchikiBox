#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"春", FORMAT, sizeof FORMAT);
    get(6, Big);
    get(2 | Raw, Big);
    get(6 | Raw, Big);
    get(Zero | 16, Big);
    get(4 | Zero, Big);
    size(2);
    size(4);
    get(Raw | 8, Big);
    finish();
}
