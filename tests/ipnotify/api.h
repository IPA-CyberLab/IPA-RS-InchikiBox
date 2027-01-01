#include "../pathslots/output.h"
typedef void(__stdcall *Change)(Q, const void *, D);
typedef D(__stdcall *Subscribe)(W, Change, Q, unsigned char, Q *);
API D NotifyUnicastIpAddressChange(W, Change, Q, unsigned char, Q *);
API D NotifyIpInterfaceChange(W, Change, Q, unsigned char, Q *);
API D NotifyRouteChange2(W, Change, Q, unsigned char, Q *);
API D CancelMibChangeNotify2(Q);
API Q CreateEventW(Q, int, int, const W *);
API int SetEvent(Q);
API int CloseHandle(Q);
API D WaitForSingleObject(Q, D);
API D GetCurrentThreadId(void);
