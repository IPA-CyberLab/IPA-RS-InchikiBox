#include "../pooltimer/api.h"
typedef void (*WaitRoutine)(H, H, H, U);
API H CreateThreadpoolWait(WaitRoutine, H, H);
API void SetThreadpoolWait(H, H, const Q *);
API int SetThreadpoolWaitEx(H, H, const Q *, H);
API void CloseThreadpoolWait(H);
API void WaitForThreadpoolWaitCallbacks(H, int);
API H CreateWaitableTimerW(H, int, const unsigned short *);
API int SetWaitableTimer(H, const Q *, int, H, H, int);
