#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"春";
    compare_prefix(0, 1, input, 2);
    compare_prefix(1, 1, input, 2);
    finish();
}
