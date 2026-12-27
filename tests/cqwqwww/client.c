#include "../cqbase/api.h"
void start(void) {
    observe_queue(WideClass | WideCreate, PostW | ReadW | DispatchW);
}
