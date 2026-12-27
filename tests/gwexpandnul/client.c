#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"冬", FORMAT L"\0後", sizeof(FORMAT L"\0後"));
    size(Any);
    get(Any, Big);
    get(Any | Raw, Big);
    get(Zero | Any, 8);
    get(Zero | Any, 40);
    finish();
}
