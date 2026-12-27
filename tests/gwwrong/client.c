#include "../gvword/api.h"
void start(void) {
    begin();
    blob(4, 4);
    get(16, 0);
    get(16, 1);
    get(8, 0);
    get(8, 1);
    get(2, 3);
    get(2, 5);
    get(Zero | 8, 0);
    get(Zero | 8, 1);
    finish();
}
