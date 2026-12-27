#include "../gvword/api.h"
void start(void) {
    begin();
    strings(7, L"東\0京\0", 10);
    finish();
}
