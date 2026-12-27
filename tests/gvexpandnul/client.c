#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"冬", FORMAT L"\0後", sizeof(FORMAT L"\0後"));
    size(0);
    get(0, Big);
    get(Raw, Big);
    get(Zero, 8);
    finish();
}
