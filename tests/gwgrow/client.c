#include "../gvword/api.h"
void start(void) {
    begin();
    env(L"あいうえおかきくけこさしすせそたちつてと", FORMAT, sizeof FORMAT);
    size(Any);
    get(Any | Zero, 34);
    get(Any | Zero, 36);
    get(Any | Zero, 38);
    get(Any | Zero, 44);
    get(Any | Zero, 46);
    get(2, Big);
    get(Any | Raw, Big);
    finish();
}
