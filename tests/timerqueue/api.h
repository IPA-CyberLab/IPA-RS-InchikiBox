#include "../regwait/api.h"
API H CreateTimerQueue(void);
API int CreateTimerQueueTimer(H *, H, Notify, H, U, U, U);
API int ChangeTimerQueueTimer(H, H, U, U);
API int DeleteTimerQueueTimer(H, H, H);
API int DeleteTimerQueue(H);
API int DeleteTimerQueueEx(H, H);
