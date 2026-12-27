#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"秋", FORMAT, sizeof FORMAT - 2);
    size(0);
    get(0, Big);
    get(Raw, Big);
    get(Zero | Raw, sizeof FORMAT - 2);
    get(Zero, 8);
    finish();
}
