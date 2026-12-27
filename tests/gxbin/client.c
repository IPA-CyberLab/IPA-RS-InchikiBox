#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"書庫";
    compare_prefix(0, 3, input, 4);
    compare_prefix(1, 3, input, 4);
    finish();
}
