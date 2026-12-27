#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"春", FORMAT, sizeof FORMAT);
    size(Any);
    get(Any | Zero, 0);
    get(Any | Zero, 2);
    get(Any | Zero, 7);
    get(Any | Zero, 8);
    get(Any | Zero, 16);
    get(Any | Zero, 34);
    get(Any | Zero, 35);
    get(Any | Zero, 36);
    finish();
}
