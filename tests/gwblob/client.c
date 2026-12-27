#include "../gvword/api.h"
void start(void) {
    begin();
    blob(3, 9);
    size(24);
    size(72);
    get(24, 1);
    get(72, 1);
    get(24, 4);
    get(72, 8);
    get(8, 9);
    get(Zero | 72, 9);
    finish();
}
