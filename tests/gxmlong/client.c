#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"東\0京駅";
    compare_prefix(0, 7, input, 6);
    compare_prefix(1, 7, input, 6);
    finish();
}
