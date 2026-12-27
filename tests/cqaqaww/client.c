#include "../cqbase/api.h"
void start(void) {
    observe_queue(0, ReadW | DispatchW);
}
