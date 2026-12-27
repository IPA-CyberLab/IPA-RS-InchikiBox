#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"";
    compare_prefix(0, 1, input, 0);
    compare_prefix(1, 1, input, 0);
    finish();
}
