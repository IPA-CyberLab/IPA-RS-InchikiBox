#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"春", FORMAT, sizeof FORMAT);
    size(0);
    size(Any);
    size(Raw);
    get(0, Big);
    get(Raw, Big);
    get(2, Big);
    get(4, Big);
    get(4 | Raw, Big);
    finish();
}
