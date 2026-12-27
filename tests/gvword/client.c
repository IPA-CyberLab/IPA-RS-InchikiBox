#include "api.h"
void start(void) {
    begin();
    blob(4, 4);
    size(0);
    get(0, Small);
    get(16, Big);
    get(Any, Big);
    get(24, Big);
    get(64, Big);
    get(Zero | 1, Big);
    finish();
}
