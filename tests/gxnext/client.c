#include "../gxterm/api.h"
void start(void) {
    begin();
    static const W input[] = L"書庫名";
    compare_prefix(0, 1, input, 4);
    compare_prefix(1, 1, input, 4);
    finish();
}
