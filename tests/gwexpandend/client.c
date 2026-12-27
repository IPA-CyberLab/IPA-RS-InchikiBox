#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"秋", FORMAT, sizeof FORMAT - 2);
    size(Any);
    get(Any, Big);
    get(Any | Raw, Big);
    get(Zero | Raw | Any, sizeof FORMAT - 2);
    get(Zero | Any, 8);
    get(Zero | Any, 34);
    finish();
}
