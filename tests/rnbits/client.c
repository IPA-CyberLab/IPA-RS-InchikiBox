#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    subscribe(root, 0x100);
    subscribe(root, 0x80000000u);
    subscribe(root, Independent);
    subscribe(root, Name | LastSet | 0x100);
    complete();
}
