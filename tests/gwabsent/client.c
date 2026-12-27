#include "../gvword/api.h"
void start(void) {
    begin();
    env(0, FORMAT, sizeof FORMAT);
    size(Any);
    size(Any | Raw);
    get(Any, Big);
    get(2, Big);
    get(Any | Raw, Big);
    get(Any | Zero, 12);
    get(Any | Zero, 36);
    finish();
}
