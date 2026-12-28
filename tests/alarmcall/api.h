#include "../services/winsvc.h"
enum { Phases = 3 };
#define TIMER L"Local\\IB-SessionTimer-0CE1"
typedef unsigned long long Q;
API H CreateWaitableTimerW(H, D, const W *);
API H OpenWaitableTimerW(D, D, const W *);
API D SetWaitableTimer(H, const Q *, D, H, H, D);
API D CancelWaitableTimer(H);
static const Q soon = 0ull - 50000, later = 0ull - 600000000;
