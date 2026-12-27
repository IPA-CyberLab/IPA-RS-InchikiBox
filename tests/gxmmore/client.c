#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"春\0夏\0秋\0冬";
    compare_prefix(0, 7, input, 14);
    compare_prefix(1, 7, input, 14);
    finish();
}
