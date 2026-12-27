#include "../gvword/api.h"
void start(void) {
    begin();
    strings(1, L"東\0京", 8);
    finish();
}
