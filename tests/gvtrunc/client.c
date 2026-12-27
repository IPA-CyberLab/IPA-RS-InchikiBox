#include "../gvword/api.h"
void start(void) {
    begin();
    strings(7, L"東\0京", 6);
    finish();
}
