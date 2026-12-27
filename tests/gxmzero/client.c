#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"東\0京\0";
    compare_prefix(0, 7, input, 8);
    compare_prefix(1, 7, input, 8);
    finish();
}
