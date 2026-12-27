#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"あいうえおかきくけこさしすせそたちつてと", FORMAT, sizeof FORMAT);
    size(0);
    get(Zero, 38);
    get(Zero, 44);
    get(Zero, 46);
    get(0, Big);
    get(Raw, Big);
    finish();
}
