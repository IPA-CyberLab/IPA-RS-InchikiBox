#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"春";
    compare_prefix(0, 7, input, 2);
    compare_prefix(1, 7, input, 2);
    finish();
}
