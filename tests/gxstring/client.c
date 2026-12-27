#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"春夏秋冬";
    compare_prefix(0, 1, input, 8);
    compare_prefix(1, 1, input, 8);
    finish();
}
