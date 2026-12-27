#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"木", L"%inchikibox_gv%", 32);
    size(2);
    get(2, 32);
    get(2, Big);
    get(2, 4);
    get(Any, 31);
    get(4 | Raw, 32);
    finish();
}
