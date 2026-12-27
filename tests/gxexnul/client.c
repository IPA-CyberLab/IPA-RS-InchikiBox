#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"書\0庫";
    compare_prefix(0, 2, input, 4);
    compare_prefix(1, 2, input, 4);
    finish();
}
