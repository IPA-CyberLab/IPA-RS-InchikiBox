#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"春", FORMAT, sizeof FORMAT);
    size(Any | Raw);
    get(Any | Raw | Zero, 34);
    get(Any | Raw, 36);
    get(Any | Raw, 38);
    get(2 | Raw, Big);
    get(4, Big);
    get(4 | Zero, 8);
    finish();
}
