#include "../pathslots/output.h"
API D GetCurrentProcessId(void);
API D GetLastError(void);
API int ProcessIdToSessionId(D, D *);
API void WTSFreeMemory(void *);
API int WTSQuerySessionInformationA(Q, D, D, void **, D *);
API int WTSQuerySessionInformationW(Q, D, D, void **, D *);
