#include "../poolwork/api.h"
API H CreateThreadpoolTimer(Work, H, H);
API void SetThreadpoolTimer(H, const Q *, U, U);
API int SetThreadpoolTimerEx(H, const Q *, U, U);
API int IsThreadpoolTimerSet(H);
API void WaitForThreadpoolTimerCallbacks(H, int);
API void CloseThreadpoolTimer(H);
API void GetSystemTimeAsFileTime(Q *);
static const Q soon = 0ull - 150000, later = 0ull - 600000000, immediate = 0;
