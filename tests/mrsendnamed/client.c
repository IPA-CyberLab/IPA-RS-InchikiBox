#include "../mrbase/api.h"
void start(void) {
    key_command(8, 0x100, 'D', Ctrl | Shift, 0);
}
