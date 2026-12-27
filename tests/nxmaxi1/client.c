#include "../nxbase/api.h"
void start(void) {
    inspect_frame(MainStyle ^ 0x20000, 0, 0, 1);
}
