// Isolate the status chosen before DLL_PROCESS_DETACH. No delay loads.
#include "../delay/common.h"
API U Started(void);
void start(void) {
    if (!Started())
        ExitProcess(88);
    mark('m');
    ExitProcess(71);
}
