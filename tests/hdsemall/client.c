#include "../hdwait/api.h"
void start(void) {
    semaphore(Wait | Modify);
}
