#include "../gvword/api.h"
void start(void) {
    begin();
    blob(0, 6);
    size(0);
    get(1, 6);
    get(8, Big);
    get(Zero | Any, 4);
    get(Any, 8);
    get(2, Big);
    finish();
}
