#include "../gvword/api.h"
void start(void) {
    begin();
    env(0, FORMAT, sizeof FORMAT);
    size(0);
    size(Raw);
    get(0, Big);
    get(2, Big);
    get(Raw, Big);
    get(Zero, 12);
    finish();
}
