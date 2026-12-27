#include "../gvword/api.h"
void start(void) {
    begin();
    blob(4, 4);
    get(0, 0);
    get(Zero, 1);
    get(Zero, 2);
    get(Zero, 3);
    get(Zero, 4);
    get(Zero, 5);
    get(8 | Zero, 3);
    finish();
}
